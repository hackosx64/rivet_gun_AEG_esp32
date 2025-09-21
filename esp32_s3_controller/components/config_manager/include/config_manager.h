#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    uint16_t target_speed_rpm;
    uint16_t max_speed_rpm;
    uint16_t acceleration_ramp_rpm_s;
    uint16_t deceleration_ramp_rpm_s;
    uint16_t load_current_threshold_dA;
    uint16_t drop_current_threshold_dA;
    uint16_t drop_detection_delay_ms;
    uint16_t reverse_delay_ms;
    uint16_t forced_stop_timeout_ms;
    uint16_t max_voltage_dV;
    uint16_t min_voltage_dV;
    uint16_t max_temperature_dC;
    uint16_t max_current_dA;
    uint16_t derate_start_current_dA;
    uint16_t derate_end_current_dA;
    uint16_t log_capacity;
    bool log_enabled;
    bool wifi_sta_enabled;
    char wifi_sta_ssid[32];
    char wifi_sta_password[64];
} app_config_t;

typedef void (*config_update_cb_t)(const app_config_t *config);

esp_err_t config_manager_init(void);
const app_config_t *config_manager_get(void);
esp_err_t config_manager_save(const app_config_t *config);
void config_manager_register_callback(config_update_cb_t cb);

#ifdef __cplusplus
}
#endif

#endif /* CONFIG_MANAGER_H */
