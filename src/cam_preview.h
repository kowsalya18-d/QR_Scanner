#pragma once

#include "esp_err.h"
#include "esp_camera.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Start lightweight HTTP camera preview server on port 80 (GET / and GET /jpg).
 *        Zero CPU overhead when no browser is viewing.
 */
esp_err_t cam_preview_start(void);

/**
 * @brief Called by camera_capture_task on each captured frame.
 *        Encodes a JPEG only when an HTTP client is actively waiting for /jpg.
 */
void cam_preview_on_frame(const camera_fb_t *fb);

#ifdef __cplusplus
}
#endif
