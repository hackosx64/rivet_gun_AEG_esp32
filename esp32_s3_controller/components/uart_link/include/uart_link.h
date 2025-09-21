#ifndef UART_LINK_H
#define UART_LINK_H

#include <stdbool.h>
#include "esp_err.h"
#include "esc_protocol.h"
#include "config_manager.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*uart_link_telemetry_cb_t)(const esc_telemetry_payload_t *payload);
typedef void (*uart_link_ack_cb_t)(esc_command_id_t command, bool success);

esp_err_t uart_link_init(void);
void uart_link_register_telemetry_callback(uart_link_telemetry_cb_t cb);
void uart_link_register_ack_callback(uart_link_ack_cb_t cb);
esp_err_t uart_link_send_start(const app_config_t *config, bool reverse);
esp_err_t uart_link_send_stop(void);
esp_err_t uart_link_send_speed(uint16_t rpm);
esp_err_t uart_link_send_reverse(const app_config_t *config);
esp_err_t uart_link_request_status(void);
esp_err_t uart_link_send_calibration(void);
esp_err_t uart_link_update_limits(const app_config_t *config);
void uart_link_set_sensor_state(bool home_active, bool rew_active);

#ifdef __cplusplus
}
#endif

#endif /* UART_LINK_H */
