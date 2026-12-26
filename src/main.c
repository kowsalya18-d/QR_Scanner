#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_flash.h"
#include "esp_psram.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "esp_camera.h"

#include "camera_pins.h"
#include "cam_preview.h"
#include "who_qrcode_task.hpp"
#include "wifi_sntp_mqtt.h"

static const char *TAG = "qr_scanner";

#define FRAME_WIDTH  320
#define FRAME_HEIGHT 240
#define STATS_INTERVAL_MS 5000

static QueueHandle_t s_frame_queue = NULL;
static QueueHandle_t s_result_queue = NULL;

static void log_hardware_info(void)
{
    uint32_t flash_size = 0;
    if (esp_flash_get_size(NULL, &flash_size) == ESP_OK) {
        ESP_LOGI(TAG, "Flash size: %lu MB", (unsigned long)(flash_size / (1024 * 1024)));
    }

    size_t psram_size = esp_psram_get_size();
    ESP_LOGI(TAG, "PSRAM size: %u MB (free PSRAM: %u bytes, free internal: %u bytes)",
             (unsigned int)(psram_size / (1024 * 1024)),
             (unsigned int)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             (unsigned int)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
}

static esp_err_t init_camera(void)
{
    camera_config_t config = {
        .pin_pwdn = CAM_PIN_PWDN,
        .pin_reset = CAM_PIN_RESET,
        .pin_xclk = CAM_PIN_XCLK,
        .pin_sccb_sda = CAM_PIN_SIOD,
        .pin_sccb_scl = CAM_PIN_SIOC,
        .pin_d7 = CAM_PIN_D7,
        .pin_d6 = CAM_PIN_D6,
        .pin_d5 = CAM_PIN_D5,
        .pin_d4 = CAM_PIN_D4,
        .pin_d3 = CAM_PIN_D3,
        .pin_d2 = CAM_PIN_D2,
        .pin_d1 = CAM_PIN_D1,
        .pin_d0 = CAM_PIN_D0,
        .pin_vsync = CAM_PIN_VSYNC,
        .pin_href = CAM_PIN_HREF,
        .pin_pclk = CAM_PIN_PCLK,

        // 12 MHz XCLK prevents DVP DMA line drops (FB-SIZE mismatch) on GC2145 + PSRAM
        .xclk_freq_hz = 12000000,
        .ledc_timer = LEDC_TIMER_0,
        .ledc_channel = LEDC_CHANNEL_0,

        .pixel_format = PIXFORMAT_RGB565,
        .frame_size = FRAMESIZE_QVGA,
        .jpeg_quality = 12,
        .fb_count = 3,
        .fb_location = CAMERA_FB_IN_PSRAM,
        .grab_mode = CAMERA_GRAB_LATEST,
    };

    esp_err_t err = esp_camera_init(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Camera init failed: 0x%x", err);
        return err;
    }

    sensor_t *s = esp_camera_sensor_get();
    if (s) {
        ESP_LOGI(TAG, "Camera sensor PID: 0x%04x", s->id.PID);
    }
    return ESP_OK;
}

static void camera_capture_task(void *arg)
{
    ESP_LOGI(TAG, "Camera capture task started on core %d", xPortGetCoreID());
    while (true) {
        camera_fb_t *fb = esp_camera_fb_get();
        if (!fb) {
            ESP_LOGW(TAG, "Camera capture failed");
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }

        cam_preview_on_frame(fb);

        if (xQueueSend(s_frame_queue, &fb, 0) != pdTRUE) {
            esp_camera_fb_return(fb);
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

static void qr_publish_task(void *arg)
{
    qr_result_t res;
    char last_payload[QR_RESULT_MAX_LEN] = {0};
    int64_t last_publish_us = 0;
    const int64_t debounce_us = (int64_t)CONFIG_QR_DEBOUNCE_SECONDS * 1000000LL;
    char ts_buf[32];

    ESP_LOGI(TAG, "Publish task started on core %d (debounce: %d s)",
             xPortGetCoreID(), CONFIG_QR_DEBOUNCE_SECONDS);

    while (true) {
        if (xQueueReceive(s_result_queue, &res, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        format_timestamp(ts_buf, sizeof(ts_buf));
        int64_t now_us = esp_timer_get_time();
        bool is_same = (strcmp(res.payload, last_payload) == 0);
        bool within_debounce = (last_publish_us > 0) && ((now_us - last_publish_us) < debounce_us);

        if (is_same && within_debounce) {
            ESP_LOGI(TAG, "[%s] DUPLICATE SUPPRESSED (%.2f ms): %s",
                     ts_buf, res.decode_time_us / 1000.0, res.payload);
            continue;
        }

        ESP_LOGI(TAG, "[%s] QR DETECTED (decode %.2f ms): %s",
                 ts_buf, res.decode_time_us / 1000.0, res.payload);

        esp_err_t pub_err = mqtt_publish_qr(res.payload);
        if (pub_err == ESP_OK) {
            ESP_LOGI(TAG, "[%s] MQTT PUBLISHED -> topic '%s'", ts_buf, CONFIG_QR_MQTT_TOPIC);
        } else if (pub_err == ESP_ERR_INVALID_STATE) {
            ESP_LOGW(TAG, "[%s] MQTT SKIPPED (broker not connected)", ts_buf);
        } else {
            ESP_LOGE(TAG, "[%s] MQTT PUBLISH FAILED (err=0x%x)", ts_buf, pub_err);
        }

        strncpy(last_payload, res.payload, sizeof(last_payload) - 1);
        last_payload[sizeof(last_payload) - 1] = '\0';
        last_publish_us = now_us;
    }
}

static void perf_monitor_task(void *arg)
{
    uint64_t prev_qr_runtime = 0;
    uint64_t prev_total_runtime = 0;
    bool has_prev = false;

    double cpu_sum = 0.0;
    double cpu_max = 0.0;
    uint32_t cpu_samples = 0;

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(STATS_INTERVAL_MS));

        TaskHandle_t qr_handle = who_qrcode_get_task_handle();
        UBaseType_t num_tasks = uxTaskGetNumberOfTasks();
        TaskStatus_t *tasks = (TaskStatus_t *)pvPortMalloc(num_tasks * sizeof(TaskStatus_t));
        if (tasks) {
            configRUN_TIME_COUNTER_TYPE total_runtime = 0;
            UBaseType_t count = uxTaskGetSystemState(tasks, num_tasks, &total_runtime);
            uint64_t qr_runtime = 0;
            for (UBaseType_t i = 0; i < count; i++) {
                if (tasks[i].xHandle == qr_handle) {
                    qr_runtime = tasks[i].ulRunTimeCounter;
                    break;
                }
            }
            vPortFree(tasks);

            if (has_prev && total_runtime > prev_total_runtime) {
                uint64_t delta_total = total_runtime - prev_total_runtime;
                uint64_t delta_qr = qr_runtime - prev_qr_runtime;
                // Dual-core ESP32-S3: total_runtime is wall-clock time; multiply by 100% for single-core load
                double qr_cpu_pct = (100.0 * (double)delta_qr) / (double)delta_total;
                if (qr_cpu_pct > 100.0) {
                    qr_cpu_pct = 100.0;
                }
                cpu_samples++;
                cpu_sum += qr_cpu_pct;
                if (qr_cpu_pct > cpu_max) {
                    cpu_max = qr_cpu_pct;
                }

                qr_perf_stats_t perf = {0};
                who_qrcode_get_perf_stats(&perf);
                ESP_LOGI(TAG,
                         "PERF (%ds): who_qrcode CPU=%.1f%% (avg=%.1f%%, max=%.1f%%) | "
                         "frames=%lu, ok=%lu | decode ms: last=%.2f min=%.2f avg=%.2f max=%.2f | "
                         "WiFi=%s MQTT=%s",
                         STATS_INTERVAL_MS / 1000,
                         qr_cpu_pct, cpu_sum / cpu_samples, cpu_max,
                         (unsigned long)perf.frames_processed,
                         (unsigned long)perf.decodes_ok,
                         perf.last_decode_ms, perf.min_decode_ms,
                         perf.avg_decode_ms, perf.max_decode_ms,
                         wifi_is_connected() ? "ON" : "OFF",
                         mqtt_is_connected() ? "ON" : "OFF");
            }
            prev_qr_runtime = qr_runtime;
            prev_total_runtime = total_runtime;
            has_prev = true;
        }
    }
}

void app_main(void)
{
    log_hardware_info();
    ESP_ERROR_CHECK(wifi_sntp_mqtt_init());

    if (init_camera() != ESP_OK) {
        ESP_LOGE(TAG, "Halting due to camera init failure");
        return;
    }

    s_frame_queue = xQueueCreate(2, sizeof(camera_fb_t *));
    s_result_queue = xQueueCreate(4, sizeof(qr_result_t));
    if (!s_frame_queue || !s_result_queue) {
        ESP_LOGE(TAG, "Failed to create queues");
        return;
    }

    ESP_ERROR_CHECK(who_qrcode_task_start(s_frame_queue, s_result_queue, FRAME_WIDTH, FRAME_HEIGHT));
    xTaskCreatePinnedToCore(camera_capture_task, "cam_capture", 4096, NULL, 4, NULL, 0);
    xTaskCreatePinnedToCore(qr_publish_task, "qr_publish", 4096, NULL, 2, NULL, 0);
    xTaskCreatePinnedToCore(perf_monitor_task, "perf_mon", 4096, NULL, 1, NULL, 0);
}
