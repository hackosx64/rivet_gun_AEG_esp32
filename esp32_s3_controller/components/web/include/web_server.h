#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include "esp_err.h"
#include "esc_protocol.h"
#include "control_logic.h"
#include "config_manager.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t web_server_start(const app_config_t *config);
void web_server_update_config(const app_config_t *config);
void web_server_update_state(control_state_t state);
void web_server_update_telemetry(const esc_telemetry_payload_t *telemetry);
void web_server_enable_ap_mode(bool enable);

#ifdef __cplusplus
}
#endif

#endif /* WEB_SERVER_H */
