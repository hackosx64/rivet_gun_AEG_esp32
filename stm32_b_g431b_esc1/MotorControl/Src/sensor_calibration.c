#include "sensor_calibration.h"
#include "fault_manager.h"
#include "mc_api.h"

static bool s_running = false;

void SensorCalibration_Init(void)
{
    s_running = false;
}

void SensorCalibration_Request(void)
{
    if (s_running)
    {
        return;
    }

    s_running = true;
    if (!MC_StartCalibrationMotor1())
    {
        s_running = false;
        FaultManager_SetFault(ESC_FAULT_SENSOR);
    }
}

bool SensorCalibration_IsRunning(void)
{
    return s_running;
}

void SensorCalibration_OnCompleted(bool success)
{
    s_running = false;
    if (!success)
    {
        FaultManager_SetFault(ESC_FAULT_SENSOR);
    }
}
