#pragma once

#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize NVS, Wi-Fi STA, SNTP, and MQTT client using menuconfig settings.
 */
esp_err_t wifi_sntp_mqtt_init(void);

/**
 * @brief Check whether Wi-Fi has an IP address.
 */
bool wifi_is_connected(void);

/**
 * @brief Check whether the MQTT client is currently connected to the broker.
 */
bool mqtt_is_connected(void);

/**
 * @brief Publish a string payload to the configured MQTT topic.
 *
 * @return ESP_OK if queued/published, ESP_ERR_INVALID_STATE if MQTT is not connected,
 *         or ESP_FAIL on publish error.
 */
esp_err_t mqtt_publish_qr(const char *payload);

/**
 * @brief Format current local time into buf as "YYYY-MM-DD HH:MM:SS".
 *        Falls back to uptime if SNTP has not synced yet.
 */
void format_timestamp(char *buf, size_t buf_len);

#ifdef __cplusplus
}
#endif
