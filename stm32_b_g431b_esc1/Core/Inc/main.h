#ifndef MAIN_H
#define MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32g4xx_hal.h"
#include "esc_protocol.h"

void Error_Handler(void);

/* Peripheral handles -------------------------------------------------------*/
extern UART_HandleTypeDef huart1;
extern TIM_HandleTypeDef htim6;
extern ADC_HandleTypeDef hadc1;

#ifdef __cplusplus
}
#endif

#endif /* MAIN_H */
