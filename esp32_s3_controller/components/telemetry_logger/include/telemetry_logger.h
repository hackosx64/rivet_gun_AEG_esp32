#ifndef TELEMETRY_LOGGER_H
#define TELEMETRY_LOGGER_H

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "esc_protocol.h"
#include "config_manager.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t telemetry_logger_init(const app_config_t *config);
void telemetry_logger_update_config(const app_config_t *config);
void telemetry_logger_append(const esc_telemetry_payload_t *telemetry);
esp_err_t telemetry_logger_flush_to_csv(const char *path);
size_t telemetry_logger_get_count(void);
void telemetry_logger_clear(void);

#ifdef __cplusplus
}
#endif

#endif /* TELEMETRY_LOGGER_H */
