#ifndef MOTOR_CONTROLLER_H
#define MOTOR_CONTROLLER_H

#include <stdint.h>
#include <stdbool.h>
#include "esc_protocol.h"

typedef enum
{
    MOTOR_DIRECTION_FORWARD = 0,
    MOTOR_DIRECTION_REVERSE = 1
} motor_direction_t;

typedef struct
{
    uint16_t target_speed_rpm;
    uint16_t ramp_up_rpm_s;
    uint16_t ramp_down_rpm_s;
} motor_command_t;

void MotorController_Init(void);
bool MotorController_Start(const motor_command_t *command, motor_direction_t direction);
void MotorController_Stop(bool brake_now);
bool MotorController_Reverse(const motor_command_t *command);
void MotorController_UpdateSpeed(uint16_t target_speed_rpm);
void MotorController_ApplyDerating(uint16_t current_dA);
uint16_t MotorController_GetTargetSpeed(void);
uint16_t MotorController_GetEffectiveSpeed(void);
void MotorController_OnFault(esc_fault_code_t fault);
void MotorController_ClearFault(void);
bool MotorController_IsRunning(void);

#endif /* MOTOR_CONTROLLER_H */
