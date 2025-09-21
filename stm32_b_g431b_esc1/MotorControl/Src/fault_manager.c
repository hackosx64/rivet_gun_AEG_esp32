#include "fault_manager.h"
#include "board_config.h"
#include "motor_controller.h"

static esc_fault_code_t s_fault = ESC_FAULT_NONE;

void FaultManager_Init(void)
{
    s_fault = ESC_FAULT_NONE;
}

void FaultManager_Update(uint16_t current_dA, uint16_t voltage_dV, int16_t temperature_dC)
{
    if (current_dA >= BOARD_CURRENT_HARD_LIMIT_DA)
    {
        s_fault = ESC_FAULT_OVERCURRENT;
    }
    else if (voltage_dV > BOARD_BUS_VOLTAGE_MAX_DV)
    {
        s_fault = ESC_FAULT_OVERVOLTAGE;
    }
    else if (voltage_dV < BOARD_BUS_VOLTAGE_MIN_DV)
    {
        s_fault = ESC_FAULT_UNDERVOLTAGE;
    }
    else if (temperature_dC > (int16_t)BOARD_TEMPERATURE_MAX_DC)
    {
        s_fault = ESC_FAULT_OVERTEMPERATURE;
    }

    if (s_fault != ESC_FAULT_NONE)
    {
        MotorController_OnFault(s_fault);
    }
}

void FaultManager_SetFault(esc_fault_code_t fault)
{
    s_fault = fault;
    if (fault != ESC_FAULT_NONE)
    {
        MotorController_OnFault(fault);
    }
}

esc_fault_code_t FaultManager_GetFault(void)
{
    return s_fault;
}

bool FaultManager_HasFault(void)
{
    return s_fault != ESC_FAULT_NONE;
}

void FaultManager_Clear(void)
{
    s_fault = ESC_FAULT_NONE;
    MotorController_ClearFault();
}
