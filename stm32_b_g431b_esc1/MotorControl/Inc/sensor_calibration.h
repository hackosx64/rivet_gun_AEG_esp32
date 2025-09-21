#ifndef SENSOR_CALIBRATION_H
#define SENSOR_CALIBRATION_H

#include <stdbool.h>
#include <stdint.h>

void SensorCalibration_Init(void);
void SensorCalibration_Request(void);
bool SensorCalibration_IsRunning(void);
void SensorCalibration_OnCompleted(bool success);

#endif /* SENSOR_CALIBRATION_H */
