#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "config_manager.h"
#include "storage.h"
#include "led_status.h"
#include "uart_link.h"
#include "control_logic.h"
#include "web_server.h"
#include "telemetry_logger.h"

static const char *TAG = "app";

static void uart_telemetry_callback(const esc_telemetry_payload_t *payload);
static void uart_ack_callback(esc_command_id_t command, bool success);
static void wifi_toggle_callback(bool enable);

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    ESP_ERROR_CHECK(storage_init());
    ESP_ERROR_CHECK(config_manager_init());
    const app_config_t *config = config_manager_get();
    ESP_ERROR_CHECK(telemetry_logger_init(config));
    ESP_ERROR_CHECK(led_status_init());
    ESP_ERROR_CHECK(uart_link_init());
    ESP_ERROR_CHECK(control_logic_init(config));

    control_logic_register_wifi_callback(wifi_toggle_callback);
    uart_link_register_telemetry_callback(uart_telemetry_callback);
    uart_link_register_ack_callback(uart_ack_callback);
    ESP_ERROR_CHECK(uart_link_update_limits(config));

    ESP_ERROR_CHECK(web_server_start(config));
    web_server_update_config(config);

    ESP_LOGI(TAG, "System ready");

    while (true)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
        control_state_t state = control_logic_get_state();
        web_server_update_state(state);
    }
}

static void uart_telemetry_callback(const esc_telemetry_payload_t *payload)
{
    control_logic_handle_telemetry(payload);
    web_server_update_telemetry(payload);
    web_server_update_state(control_logic_get_state());
}

static void uart_ack_callback(esc_command_id_t command, bool success)
{
    control_logic_handle_ack(command, success);
    web_server_update_state(control_logic_get_state());
}

static void wifi_toggle_callback(bool enable)
{
    web_server_enable_ap_mode(enable);
    if (enable)
    {
        led_status_set_pattern(LED_PATTERN_WIFI_AP);
        led_status_set_color(0, 0, 64);
    }
}
