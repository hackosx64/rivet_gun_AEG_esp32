#include "motor_controller.h"
#include "board_config.h"
#include "fault_manager.h"
#include "mc_api.h"

static motor_command_t s_command;
static motor_direction_t s_direction = MOTOR_DIRECTION_FORWARD;
static uint16_t s_effective_target_rpm = 0U;
static bool s_running = false;
static esc_fault_code_t s_active_fault = ESC_FAULT_NONE;

void MotorController_Init(void)
{
    s_command.target_speed_rpm = BOARD_MAX_SPEED_RPM;
    s_command.ramp_up_rpm_s = BOARD_ACCELERATION_RAMP_RPM_S;
    s_command.ramp_down_rpm_s = BOARD_DECELERATION_RAMP_RPM_S;
    s_effective_target_rpm = s_command.target_speed_rpm;
    s_active_fault = ESC_FAULT_NONE;
    s_running = false;
}

bool MotorController_Start(const motor_command_t *command, motor_direction_t direction)
{
    if (command == NULL || FaultManager_HasFault())
    {
        return false;
    }

    s_command = *command;
    s_direction = direction;

    int16_t signed_speed = (direction == MOTOR_DIRECTION_FORWARD)
                               ? (int16_t)s_command.target_speed_rpm
                               : -(int16_t)s_command.target_speed_rpm;

    if (!MC_StartMotor1())
    {
        return false;
    }

    (void)MC_ProgramSpeedRampMotor1(signed_speed, s_command.ramp_up_rpm_s);
    s_effective_target_rpm = s_command.target_speed_rpm;
    s_running = true;
    s_active_fault = ESC_FAULT_NONE;
    return true;
}

void MotorController_Stop(bool brake_now)
{
    if (!s_running)
    {
        return;
    }

    if (brake_now)
    {
        (void)MC_ProgramTorqueRampMotor1(0, BOARD_DECELERATION_RAMP_RPM_S);
        (void)MC_StopMotor1();
    }
    else
    {
        (void)MC_ProgramSpeedRampMotor1(0, s_command.ramp_down_rpm_s);
    }

    s_running = false;
}

bool MotorController_Reverse(const motor_command_t *command)
{
    MotorController_Stop(true);

    motor_command_t cmd = *command;
    return MotorController_Start(&cmd, (s_direction == MOTOR_DIRECTION_FORWARD)
                                           ? MOTOR_DIRECTION_REVERSE
                                           : MOTOR_DIRECTION_FORWARD);
}

void MotorController_UpdateSpeed(uint16_t target_speed_rpm)
{
    if (!s_running)
    {
        s_command.target_speed_rpm = target_speed_rpm;
        s_effective_target_rpm = target_speed_rpm;
        return;
    }

    s_command.target_speed_rpm = target_speed_rpm;
    s_effective_target_rpm = target_speed_rpm;

    int16_t signed_speed = (s_direction == MOTOR_DIRECTION_FORWARD)
                               ? (int16_t)s_effective_target_rpm
                               : -(int16_t)s_effective_target_rpm;
    (void)MC_ProgramSpeedRampMotor1(signed_speed, s_command.ramp_up_rpm_s);
}

void MotorController_ApplyDerating(uint16_t current_dA)
{
    if (!s_running)
    {
        return;
    }

    if (current_dA <= BOARD_CURRENT_SOFT_START_DA)
    {
        s_effective_target_rpm = s_command.target_speed_rpm;
    }
    else if (current_dA >= BOARD_CURRENT_SOFT_END_DA)
    {
        s_effective_target_rpm = (uint16_t)((s_command.target_speed_rpm * 70U) / 100U);
    }
    else
    {
        uint32_t range = BOARD_CURRENT_SOFT_END_DA - BOARD_CURRENT_SOFT_START_DA;
        uint32_t delta = current_dA - BOARD_CURRENT_SOFT_START_DA;
        uint32_t scale = 100U - (delta * 30U) / range;
        s_effective_target_rpm = (uint16_t)((s_command.target_speed_rpm * scale) / 100U);
    }

    int16_t signed_speed = (s_direction == MOTOR_DIRECTION_FORWARD)
                               ? (int16_t)s_effective_target_rpm
                               : -(int16_t)s_effective_target_rpm;
    (void)MC_ProgramSpeedRampMotor1(signed_speed, s_command.ramp_up_rpm_s);
}

uint16_t MotorController_GetTargetSpeed(void)
{
    return s_command.target_speed_rpm;
}

uint16_t MotorController_GetEffectiveSpeed(void)
{
    return s_effective_target_rpm;
}

void MotorController_OnFault(esc_fault_code_t fault)
{
    s_active_fault = fault;
    MotorController_Stop(true);
}

void MotorController_ClearFault(void)
{
    s_active_fault = ESC_FAULT_NONE;
}

bool MotorController_IsRunning(void)
{
    return s_running;
}
