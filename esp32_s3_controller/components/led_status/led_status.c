#include "led_status.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "driver/rmt_tx.h"
#include "led_strip.h"

#define LED_STATUS_GPIO GPIO_NUM_46

static const char *TAG = "led_status";
static led_strip_handle_t s_led_strip = NULL;
static led_pattern_t s_pattern = LED_PATTERN_OFF;
static uint8_t s_color_r = 0;
static uint8_t s_color_g = 32;
static uint8_t s_color_b = 0;
static bool s_toggle_state = false;
static esp_timer_handle_t s_timer = NULL;

static void led_status_apply(bool on)
{
    if (s_led_strip == NULL)
    {
        return;
    }

    if (on)
    {
        ESP_ERROR_CHECK(led_strip_set_pixel(s_led_strip, 0, s_color_r, s_color_g, s_color_b));
    }
    else
    {
        ESP_ERROR_CHECK(led_strip_set_pixel(s_led_strip, 0, 0, 0, 0));
    }
    ESP_ERROR_CHECK(led_strip_refresh(s_led_strip));
}

static void led_status_timer_cb(void *arg)
{
    (void)arg;
    switch (s_pattern)
    {
    case LED_PATTERN_OFF:
        led_status_apply(false);
        break;
    case LED_PATTERN_SOLID:
        led_status_apply(true);
        break;
    case LED_PATTERN_BLINK_SLOW:
        s_toggle_state = !s_toggle_state;
        led_status_apply(s_toggle_state);
        break;
    case LED_PATTERN_BLINK_FAST:
        s_toggle_state = !s_toggle_state;
        led_status_apply(s_toggle_state);
        break;
    case LED_PATTERN_WIFI_AP:
        s_toggle_state = !s_toggle_state;
        if (s_toggle_state)
        {
            ESP_ERROR_CHECK(led_strip_set_pixel(s_led_strip, 0, 0, 0, 64));
            ESP_ERROR_CHECK(led_strip_refresh(s_led_strip));
        }
        else
        {
            led_status_apply(false);
        }
        break;
    case LED_PATTERN_CALIBRATING:
        s_toggle_state = !s_toggle_state;
        if (s_toggle_state)
        {
            ESP_ERROR_CHECK(led_strip_set_pixel(s_led_strip, 0, 64, 32, 0));
            ESP_ERROR_CHECK(led_strip_refresh(s_led_strip));
        }
        else
        {
            led_status_apply(false);
        }
        break;
    case LED_PATTERN_FAULT:
        s_toggle_state = !s_toggle_state;
        if (s_toggle_state)
        {
            ESP_ERROR_CHECK(led_strip_set_pixel(s_led_strip, 0, 64, 0, 0));
            ESP_ERROR_CHECK(led_strip_refresh(s_led_strip));
        }
        else
        {
            led_status_apply(false);
        }
        break;
    default:
        led_status_apply(false);
        break;
    }
}

esp_err_t led_status_init(void)
{
    if (s_led_strip != NULL)
    {
        return ESP_OK;
    }

    led_strip_config_t strip_config = {
        .strip_gpio_num = LED_STATUS_GPIO,
        .max_leds = 1,
        .led_model = LED_MODEL_WS2812,
        .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB,
        .flags = {
            .invert_out = false,
        },
    };

    led_strip_rmt_config_t rmt_config = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000,
        .mem_block_symbols = 64,
        .flags = {
            .with_dma = false,
        },
    };

    esp_err_t err = led_strip_new_rmt_device(&strip_config, &rmt_config, &s_led_strip);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to create LED strip: %s", esp_err_to_name(err));
        return err;
    }

    const esp_timer_create_args_t timer_args = {
        .callback = &led_status_timer_cb,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "led_status",
        .skip_unhandled_events = true,
    };
    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &s_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(s_timer, 100000)); /* 100 ms */

    led_status_apply(false);
    return ESP_OK;
}

void led_status_set_pattern(led_pattern_t pattern)
{
    s_pattern = pattern;
    s_toggle_state = false;
}

void led_status_set_color(uint8_t red, uint8_t green, uint8_t blue)
{
    s_color_r = red;
    s_color_g = green;
    s_color_b = blue;
}
