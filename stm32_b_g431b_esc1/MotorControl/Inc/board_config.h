#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

#include <stdint.h>

#define BOARD_MAX_SPEED_RPM             50000U
#define BOARD_ACCELERATION_RAMP_RPM_S    2000U
#define BOARD_DECELERATION_RAMP_RPM_S   10000U
#define BOARD_CURRENT_SOFT_START_DA      200U  /* 20 A */
#define BOARD_CURRENT_SOFT_END_DA        300U  /* 30 A */
#define BOARD_CURRENT_HARD_LIMIT_DA      350U  /* 35 A */
#define BOARD_BUS_VOLTAGE_MIN_DV         125U  /* 12.5 V */
#define BOARD_BUS_VOLTAGE_MAX_DV         240U  /* 24 V */
#define BOARD_TEMPERATURE_MAX_DC         900U  /* 90 °C */
#define BOARD_LOG_BUFFER_SIZE            32U

#endif /* BOARD_CONFIG_H */
