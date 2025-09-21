#include "config_manager.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include <string.h>

#define CONFIG_NAMESPACE "cfg"

static const char *TAG = "cfg_mgr";
static app_config_t s_config;
static config_update_cb_t s_callback = NULL;

static void config_manager_load_defaults(app_config_t *config)
{
    memset(config, 0, sizeof(*config));
    config->target_speed_rpm = 45000U;
    config->max_speed_rpm = 50000U;
    config->acceleration_ramp_rpm_s = 2000U;
    config->deceleration_ramp_rpm_s = 10000U;
    config->load_current_threshold_dA = 300U;   /* 30 A */
    config->drop_current_threshold_dA = 40U;    /* 4 A */
    config->drop_detection_delay_ms = 150U;
    config->reverse_delay_ms = 80U;
    config->forced_stop_timeout_ms = 400U;
    config->max_voltage_dV = 240U;
    config->min_voltage_dV = 125U;
    config->max_temperature_dC = 900U;
    config->max_current_dA = 350U;
    config->derate_start_current_dA = 200U;
    config->derate_end_current_dA = 300U;
    config->log_capacity = 500U;
    config->log_enabled = true;
    config->wifi_sta_enabled = false;
    strlcpy(config->wifi_sta_ssid, "", sizeof(config->wifi_sta_ssid));
    strlcpy(config->wifi_sta_password, "", sizeof(config->wifi_sta_password));
}

esp_err_t config_manager_init(void)
{
    config_manager_load_defaults(&s_config);

    nvs_handle_t handle;
    esp_err_t err = nvs_open(CONFIG_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "nvs_open failed: %s", esp_err_to_name(err));
        return err;
    }

    size_t required = sizeof(s_config);
    err = nvs_get_blob(handle, "config", &s_config, &required);
    if (err == ESP_ERR_NVS_NOT_FOUND)
    {
        ESP_LOGW(TAG, "No config in NVS, saving defaults");
        err = nvs_set_blob(handle, "config", &s_config, sizeof(s_config));
        if (err == ESP_OK)
        {
            err = nvs_commit(handle);
        }
    }
    else if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "nvs_get_blob failed: %s", esp_err_to_name(err));
    }

    nvs_close(handle);
    return err;
}

const app_config_t *config_manager_get(void)
{
    return &s_config;
}

esp_err_t config_manager_save(const app_config_t *config)
{
    if (config == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    s_config = *config;

    nvs_handle_t handle;
    esp_err_t err = nvs_open(CONFIG_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "nvs_open failed: %s", esp_err_to_name(err));
        return err;
    }

    err = nvs_set_blob(handle, "config", &s_config, sizeof(s_config));
    if (err == ESP_OK)
    {
        err = nvs_commit(handle);
    }
    nvs_close(handle);

    if (err == ESP_OK && s_callback != NULL)
    {
        s_callback(&s_config);
    }

    return err;
}

void config_manager_register_callback(config_update_cb_t cb)
{
    s_callback = cb;
    if (cb != NULL)
    {
        cb(&s_config);
    }
}
