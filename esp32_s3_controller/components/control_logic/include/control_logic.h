#ifndef CONTROL_LOGIC_H
#define CONTROL_LOGIC_H

#include <stdbool.h>
#include "esp_err.h"
#include "esc_protocol.h"
#include "config_manager.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    CONTROL_STATE_IDLE = 0,
    CONTROL_STATE_STARTING_FORWARD,
    CONTROL_STATE_RUNNING_FORWARD,
    CONTROL_STATE_BRAKING_TO_REVERSE,
    CONTROL_STATE_RUNNING_REVERSE,
    CONTROL_STATE_BRAKING_TO_IDLE,
    CONTROL_STATE_FAULT
} control_state_t;

typedef void (*control_logic_wifi_cb_t)(bool enable_ap);

esp_err_t control_logic_init(const app_config_t *config);
void control_logic_update_config(const app_config_t *config);
void control_logic_handle_telemetry(const esc_telemetry_payload_t *payload);
void control_logic_handle_ack(esc_command_id_t command, bool success);
control_state_t control_logic_get_state(void);
void control_logic_register_wifi_callback(control_logic_wifi_cb_t cb);

#ifdef __cplusplus
}
#endif

#endif /* CONTROL_LOGIC_H */
