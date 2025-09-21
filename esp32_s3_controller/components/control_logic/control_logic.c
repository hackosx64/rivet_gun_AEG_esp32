#include "control_logic.h"
#include "uart_link.h"
#include "led_status.h"
#include "telemetry_logger.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define GPIO_PWR_BUTTON GPIO_NUM_47
#define GPIO_HOME       GPIO_NUM_17
#define GPIO_REW        GPIO_NUM_18

static const char *TAG = "control";

static control_state_t s_state = CONTROL_STATE_IDLE;
static app_config_t s_config;
static esc_telemetry_payload_t s_last_telemetry = {0};
static bool s_have_telemetry = false;
static bool s_button_state = false;
static TickType_t s_button_last_change = 0;
static uint8_t s_press_count = 0;
static TickType_t s_first_press_tick = 0;
static bool s_home_active = false;
static bool s_rew_active = false;
static bool s_load_engaged = false;
static bool s_drop_detecting = false;
static TickType_t s_drop_start_tick = 0;
static bool s_reverse_pending = false;
static TickType_t s_stop_command_tick = 0;
static control_logic_wifi_cb_t s_wifi_cb = NULL;
static TaskHandle_t s_task_handle = NULL;

static void control_logic_task(void *arg);
static void control_logic_start_cycle(bool reverse);
static void control_logic_trigger_reverse(void);
static void control_logic_update_led(void);
static uint32_t ticks_to_ms(TickType_t ticks);

esp_err_t control_logic_init(const app_config_t *config)
{
    if (config == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    s_config = *config;

    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << GPIO_PWR_BUTTON) | (1ULL << GPIO_HOME) | (1ULL << GPIO_REW),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io_conf));

    BaseType_t result = xTaskCreate(control_logic_task, "ctrl", 4096, NULL, 9, &s_task_handle);
    if (result != pdPASS)
    {
        return ESP_FAIL;
    }

    return ESP_OK;
}

void control_logic_update_config(const app_config_t *config)
{
    if (config == NULL)
    {
        return;
    }
    s_config = *config;
}

void control_logic_register_wifi_callback(control_logic_wifi_cb_t cb)
{
    s_wifi_cb = cb;
}

control_state_t control_logic_get_state(void)
{
    return s_state;
}

void control_logic_handle_telemetry(const esc_telemetry_payload_t *payload)
{
    if (payload == NULL)
    {
        return;
    }

    s_last_telemetry = *payload;
    s_have_telemetry = true;
    telemetry_logger_append(payload);

    if (payload->fault != ESC_FAULT_NONE)
    {
        s_state = CONTROL_STATE_FAULT;
        control_logic_update_led();
        return;
    }

    switch (s_state)
    {
    case CONTROL_STATE_RUNNING_FORWARD:
        if (!s_load_engaged && payload->phase_current_dA >= (int16_t)s_config.load_current_threshold_dA)
        {
            s_load_engaged = true;
            ESP_LOGI(TAG, "Load engaged: %d dA", payload->phase_current_dA);
        }

        if (s_load_engaged)
        {
            if (payload->phase_current_dA <= (int16_t)s_config.drop_current_threshold_dA)
            {
                if (!s_drop_detecting)
                {
                    s_drop_detecting = true;
                    s_drop_start_tick = xTaskGetTickCount();
                }
                else if (ticks_to_ms(xTaskGetTickCount() - s_drop_start_tick) >= s_config.drop_detection_delay_ms)
                {
                    ESP_LOGI(TAG, "Detected load drop, reversing");
                    control_logic_trigger_reverse();
                }
            }
            else
            {
                s_drop_detecting = false;
            }
        }
        break;
    case CONTROL_STATE_RUNNING_REVERSE:
        if (s_home_active)
        {
            ESP_LOGI(TAG, "Home reached, stopping");
            (void)uart_link_send_stop();
            s_state = CONTROL_STATE_BRAKING_TO_IDLE;
            s_stop_command_tick = xTaskGetTickCount();
            control_logic_update_led();
        }
        break;
    default:
        break;
    }

    control_logic_update_led();
}

void control_logic_handle_ack(esc_command_id_t command, bool success)
{
    if (!success)
    {
        ESP_LOGE(TAG, "Command %u failed", command);
        s_state = CONTROL_STATE_FAULT;
        control_logic_update_led();
        return;
    }

    switch (command)
    {
    case ESC_CMD_START:
        s_state = CONTROL_STATE_RUNNING_FORWARD;
        control_logic_update_led();
        break;
    case ESC_CMD_REVERSE:
        s_state = CONTROL_STATE_RUNNING_REVERSE;
        s_load_engaged = false;
        s_drop_detecting = false;
        control_logic_update_led();
        break;
    case ESC_CMD_STOP:
        if (s_state == CONTROL_STATE_BRAKING_TO_REVERSE)
        {
            s_reverse_pending = true;
            s_stop_command_tick = xTaskGetTickCount();
        }
        else if (s_state == CONTROL_STATE_BRAKING_TO_IDLE)
        {
            s_state = CONTROL_STATE_IDLE;
            s_reverse_pending = false;
            s_load_engaged = false;
            s_drop_detecting = false;
            control_logic_update_led();
        }
        break;
    default:
        break;
    }
}

static void control_logic_task(void *arg)
{
    (void)arg;
    TickType_t last_wifi_tick = 0;
    while (true)
    {
        vTaskDelay(pdMS_TO_TICKS(20));

        bool button_now = (gpio_get_level(GPIO_PWR_BUTTON) == 0);
        TickType_t now_tick = xTaskGetTickCount();

        if (button_now != s_button_state && ticks_to_ms(now_tick - s_button_last_change) > 30)
        {
            s_button_state = button_now;
            s_button_last_change = now_tick;
            if (button_now)
            {
                if (s_state == CONTROL_STATE_IDLE || s_state == CONTROL_STATE_BRAKING_TO_IDLE)
                {
                    bool reverse = false;
                    s_home_active = (gpio_get_level(GPIO_HOME) == 0);
                    s_rew_active = (gpio_get_level(GPIO_REW) == 0);
                    uart_link_set_sensor_state(s_home_active, s_rew_active);
                    if (s_rew_active && !s_home_active)
                    {
                        reverse = true;
                    }
                    control_logic_start_cycle(reverse);
                }

                if (s_press_count == 0)
                {
                    s_first_press_tick = now_tick;
                }
                s_press_count++;
                if (s_press_count >= 3 && ticks_to_ms(now_tick - s_first_press_tick) < 2000)
                {
                    if (s_wifi_cb != NULL && ticks_to_ms(now_tick - last_wifi_tick) > 5000)
                    {
                        s_wifi_cb(true);
                        last_wifi_tick = now_tick;
                    }
                    s_press_count = 0;
                }
            }
            else
            {
                if (s_press_count > 0 && ticks_to_ms(now_tick - s_first_press_tick) > 2000)
                {
                    s_press_count = 0;
                }

                if (s_state == CONTROL_STATE_RUNNING_FORWARD && !s_rew_active)
                {
                    ESP_LOGW(TAG, "Button released before REW, reversing");
                    control_logic_trigger_reverse();
                }
            }
        }

        bool home_now = (gpio_get_level(GPIO_HOME) == 0);
        bool rew_now = (gpio_get_level(GPIO_REW) == 0);
        if (home_now != s_home_active || rew_now != s_rew_active)
        {
            s_home_active = home_now;
            s_rew_active = rew_now;
            uart_link_set_sensor_state(s_home_active, s_rew_active);
            if (s_state == CONTROL_STATE_RUNNING_FORWARD && rew_now)
            {
                ESP_LOGI(TAG, "REW sensor active");
                control_logic_trigger_reverse();
            }
        }

        if (s_reverse_pending && ticks_to_ms(now_tick - s_stop_command_tick) >= s_config.reverse_delay_ms)
        {
            ESP_LOGI(TAG, "Sending reverse command");
            (void)uart_link_send_reverse(&s_config);
            s_reverse_pending = false;
            s_state = CONTROL_STATE_BRAKING_TO_REVERSE;
            control_logic_update_led();
        }

        if (s_state == CONTROL_STATE_BRAKING_TO_IDLE && ticks_to_ms(now_tick - s_stop_command_tick) > s_config.forced_stop_timeout_ms)
        {
            s_state = CONTROL_STATE_IDLE;
            control_logic_update_led();
        }
    }
}

static void control_logic_start_cycle(bool reverse)
{
    ESP_LOGI(TAG, "Starting cycle, reverse=%d", reverse);
    if (reverse)
    {
        s_state = CONTROL_STATE_BRAKING_TO_REVERSE;
        (void)uart_link_send_reverse(&s_config);
    }
    else
    {
        s_state = CONTROL_STATE_STARTING_FORWARD;
        (void)uart_link_send_start(&s_config, false);
    }
    s_load_engaged = false;
    s_drop_detecting = false;
    control_logic_update_led();
}

static void control_logic_trigger_reverse(void)
{
    if (s_state != CONTROL_STATE_RUNNING_FORWARD)
    {
        return;
    }
    (void)uart_link_send_stop();
    s_state = CONTROL_STATE_BRAKING_TO_REVERSE;
    s_stop_command_tick = xTaskGetTickCount();
    s_reverse_pending = false;
    control_logic_update_led();
}

static void control_logic_update_led(void)
{
    switch (s_state)
    {
    case CONTROL_STATE_IDLE:
        led_status_set_pattern(LED_PATTERN_SOLID);
        led_status_set_color(0, 32, 0);
        break;
    case CONTROL_STATE_STARTING_FORWARD:
    case CONTROL_STATE_RUNNING_FORWARD:
        led_status_set_pattern(LED_PATTERN_SOLID);
        led_status_set_color(16, 48, 0);
        break;
    case CONTROL_STATE_BRAKING_TO_REVERSE:
    case CONTROL_STATE_BRAKING_TO_IDLE:
        led_status_set_pattern(LED_PATTERN_BLINK_FAST);
        led_status_set_color(32, 16, 0);
        break;
    case CONTROL_STATE_RUNNING_REVERSE:
        led_status_set_pattern(LED_PATTERN_BLINK_SLOW);
        led_status_set_color(0, 0, 48);
        break;
    case CONTROL_STATE_FAULT:
        led_status_set_pattern(LED_PATTERN_FAULT);
        break;
    default:
        break;
    }
}

static uint32_t ticks_to_ms(TickType_t ticks)
{
    return (uint32_t)(ticks * portTICK_PERIOD_MS);
}
