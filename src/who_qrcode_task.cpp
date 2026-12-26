#include "who_qrcode_task.hpp"

#include <cfloat>
#include <cstring>
#include "esp_camera.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "quirc.h"
#include "dl_image_process.hpp"

static const char *TAG = "who_qrcode";

typedef struct {
    QueueHandle_t frame_queue;
    QueueHandle_t result_queue;
    int width;
    int height;
} qr_task_ctx_t;

static TaskHandle_t s_qr_task_handle = NULL;
static qr_perf_stats_t s_perf = {
    .frames_processed = 0,
    .decodes_ok = 0,
    .last_decode_ms = 0.0,
    .min_decode_ms = 0.0,
    .max_decode_ms = 0.0,
    .avg_decode_ms = 0.0,
};
static double s_total_decode_ms = 0.0;

static void qr_decode_task(void *arg)
{
    qr_task_ctx_t *ctx = static_cast<qr_task_ctx_t *>(arg);
    struct quirc *qr = quirc_new();
    if (!qr) {
        ESP_LOGE(TAG, "Failed to allocate quirc");
        vTaskDelete(NULL);
        return;
    }

    if (quirc_resize(qr, ctx->width, ctx->height) < 0) {
        ESP_LOGE(TAG, "Failed to resize quirc (%dx%d)", ctx->width, ctx->height);
        quirc_destroy(qr);
        vTaskDelete(NULL);
        return;
    }

    dl::image::ImageTransformer image_transformer;
    ESP_LOGI(TAG, "QR decode task started (%dx%d) on core %d",
             ctx->width, ctx->height, xPortGetCoreID());

    while (true) {
        camera_fb_t *fb = nullptr;
        if (xQueueReceive(ctx->frame_queue, &fb, portMAX_DELAY) != pdTRUE || !fb) {
            continue;
        }

        int64_t t_start = esp_timer_get_time();

        int w = 0, h = 0;
        uint8_t *gray_buf = quirc_begin(qr, &w, &h);

        dl::image::img_t src_img = {
            .data = fb->buf,
            .width = static_cast<uint16_t>(fb->width),
            .height = static_cast<uint16_t>(fb->height),
            .pix_type = dl::image::DL_IMAGE_PIX_TYPE_RGB565BE,
        };
        dl::image::img_t dst_img = {
            .data = gray_buf,
            .width = static_cast<uint16_t>(w),
            .height = static_cast<uint16_t>(h),
            .pix_type = dl::image::DL_IMAGE_PIX_TYPE_GRAY,
        };

        image_transformer.set_src_img(src_img).set_dst_img(dst_img).transform();

        // Return camera framebuffer immediately after grayscale transform
        esp_camera_fb_return(fb);

        quirc_end(qr);
        int num_codes = quirc_count(qr);
        bool decoded_any = false;
        qr_result_t res = {};

        for (int i = 0; i < num_codes; i++) {
            struct quirc_code code;
            struct quirc_data data;
            quirc_extract(qr, i, &code);
            quirc_decode_error_t err = quirc_decode(&code, &data);
            if (err == QUIRC_ERROR_DATA_ECC) {
                quirc_flip(&code);
                err = quirc_decode(&code, &data);
            }
            if (!err) {
                size_t copy_len = data.payload_len;
                if (copy_len >= QR_RESULT_MAX_LEN) {
                    copy_len = QR_RESULT_MAX_LEN - 1;
                }
                std::memcpy(res.payload, data.payload, copy_len);
                res.payload[copy_len] = '\0';
                decoded_any = true;
                break; // Process one code per frame, matching esp-who who_qrcode
            }
        }

        int64_t t_end = esp_timer_get_time();
        double decode_ms = (t_end - t_start) / 1000.0;

        s_perf.frames_processed++;
        s_perf.last_decode_ms = decode_ms;
        s_total_decode_ms += decode_ms;
        if (s_perf.frames_processed == 1 || decode_ms < s_perf.min_decode_ms) {
            s_perf.min_decode_ms = decode_ms;
        }
        if (decode_ms > s_perf.max_decode_ms) {
            s_perf.max_decode_ms = decode_ms;
        }
        s_perf.avg_decode_ms = s_total_decode_ms / s_perf.frames_processed;

        if (decoded_any) {
            s_perf.decodes_ok++;
            res.decode_time_us = t_end - t_start;
            res.timestamp_us = t_end;
            if (xQueueSend(ctx->result_queue, &res, 0) != pdTRUE) {
                ESP_LOGW(TAG, "Result queue full, dropping decoded QR");
            }
        }

        // Yield to IDLE1 and pace decode loop to reduce CPU heat
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

extern "C" esp_err_t who_qrcode_task_start(QueueHandle_t frame_queue,
                                           QueueHandle_t result_queue,
                                           int width,
                                           int height)
{
    static qr_task_ctx_t ctx;
    ctx.frame_queue = frame_queue;
    ctx.result_queue = result_queue;
    ctx.width = width;
    ctx.height = height;

    BaseType_t ok = xTaskCreatePinnedToCore(
        qr_decode_task,
        "who_qrcode",
        25600,
        &ctx,
        3,
        &s_qr_task_handle,
        1);
    return (ok == pdPASS) ? ESP_OK : ESP_FAIL;
}

extern "C" TaskHandle_t who_qrcode_get_task_handle(void)
{
    return s_qr_task_handle;
}

extern "C" void who_qrcode_get_perf_stats(qr_perf_stats_t *out_stats)
{
    if (out_stats) {
        *out_stats = s_perf;
    }
}
