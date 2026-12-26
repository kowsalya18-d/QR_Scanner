#include "cam_preview.h"

#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "img_converters.h"

static const char *TAG = "cam_preview";

static httpd_handle_t s_server = NULL;
static SemaphoreHandle_t s_req_mutex = NULL;
static SemaphoreHandle_t s_done_sem = NULL;
static volatile bool s_snapshot_requested = false;
static uint8_t *s_jpg_buf = NULL;
static size_t s_jpg_len = 0;

static const char *INDEX_HTML =
    "<!DOCTYPE html><html><head><meta charset='utf-8'>"
    "<title>ESP32-S3 GC2145 QR Preview</title>"
    "<style>body{font-family:sans-serif;background:#111;color:#eee;text-align:center;margin:20px;}"
    "img{border:2px solid #4caf50;max-width:95vw;width:480px;image-rendering:auto;}</style>"
    "</head><body>"
    "<h2>ESP32-S3 GC2145 Camera Preview</h2>"
    "<p>Align your QR code inside the frame (320x240)</p>"
    "<img id='cam' src='/jpg' alt='Camera feed'/>"
    "<script>"
    "const img=document.getElementById('cam');"
    "function next(){setTimeout(()=>{img.src='/jpg?t='+Date.now();},200);}"
    "img.onload=next;img.onerror=next;"
    "</script></body></html>";

static esp_err_t index_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, INDEX_HTML, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t jpg_handler(httpd_req_t *req)
{
    if (xSemaphoreTake(s_req_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }

    // Clear any stale signal
    xSemaphoreTake(s_done_sem, 0);
    s_jpg_buf = NULL;
    s_jpg_len = 0;
    s_snapshot_requested = true;

    esp_err_t res = ESP_FAIL;
    if (xSemaphoreTake(s_done_sem, pdMS_TO_TICKS(1500)) == pdTRUE && s_jpg_buf != NULL) {
        httpd_resp_set_type(req, "image/jpeg");
        httpd_resp_set_hdr(req, "Cache-Control", "no-store, no-cache, must-revalidate");
        res = httpd_resp_send(req, (const char *)s_jpg_buf, s_jpg_len);
        free(s_jpg_buf);
        s_jpg_buf = NULL;
        s_jpg_len = 0;
    } else {
        s_snapshot_requested = false;
        httpd_resp_send_500(req);
    }

    xSemaphoreGive(s_req_mutex);
    return res;
}

void cam_preview_on_frame(const camera_fb_t *fb)
{
    if (!s_snapshot_requested || !fb) {
        return;
    }
    s_snapshot_requested = false;

    uint8_t *out_buf = NULL;
    size_t out_len = 0;
    if (fmt2jpg(fb->buf, fb->len, fb->width, fb->height, fb->format, 60, &out_buf, &out_len)) {
        s_jpg_buf = out_buf;
        s_jpg_len = out_len;
    }
    xSemaphoreGive(s_done_sem);
}

esp_err_t cam_preview_start(void)
{
    if (s_server != NULL) {
        return ESP_OK;
    }

    if (!s_req_mutex) {
        s_req_mutex = xSemaphoreCreateMutex();
    }
    if (!s_done_sem) {
        s_done_sem = xSemaphoreCreateBinary();
    }

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 6144;
    esp_err_t err = httpd_start(&s_server, &config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start HTTP preview server: 0x%x", err);
        return err;
    }

    httpd_uri_t index_uri = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = index_handler,
    };
    httpd_uri_t jpg_uri = {
        .uri = "/jpg",
        .method = HTTP_GET,
        .handler = jpg_handler,
    };

    httpd_register_uri_handler(s_server, &index_uri);
    httpd_register_uri_handler(s_server, &jpg_uri);
    ESP_LOGI(TAG, "Camera preview HTTP server started");
    return ESP_OK;
}
