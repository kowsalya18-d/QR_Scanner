#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#ifdef __cplusplus
extern "C" {
#endif

#define QR_RESULT_MAX_LEN 512

typedef struct {
    char payload[QR_RESULT_MAX_LEN];
    int64_t decode_time_us;
    int64_t timestamp_us;
} qr_result_t;

typedef struct {
    uint32_t frames_processed;
    uint32_t decodes_ok;
    double last_decode_ms;
    double min_decode_ms;
    double max_decode_ms;
    double avg_decode_ms;
} qr_perf_stats_t;

/**
 * @brief Start the QR decode FreeRTOS task (adapted from ESP-WHO who_qrcode).
 */
esp_err_t who_qrcode_task_start(QueueHandle_t frame_queue,
                                QueueHandle_t result_queue,
                                int width,
                                int height);

/**
 * @brief Return the FreeRTOS TaskHandle_t of the who_qrcode decode task.
 */
TaskHandle_t who_qrcode_get_task_handle(void);

/**
 * @brief Read current decode timing statistics.
 */
void who_qrcode_get_perf_stats(qr_perf_stats_t *out_stats);

#ifdef __cplusplus
}
#endif
