#ifndef LED_STATUS_H
#define LED_STATUS_H

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    LED_PATTERN_OFF = 0,
    LED_PATTERN_SOLID,
    LED_PATTERN_BLINK_SLOW,
    LED_PATTERN_BLINK_FAST,
    LED_PATTERN_WIFI_AP,
    LED_PATTERN_CALIBRATING,
    LED_PATTERN_FAULT
} led_pattern_t;

esp_err_t led_status_init(void);
void led_status_set_pattern(led_pattern_t pattern);
void led_status_set_color(uint8_t red, uint8_t green, uint8_t blue);

#ifdef __cplusplus
}
#endif

#endif /* LED_STATUS_H */
