#ifndef FAULT_MANAGER_H
#define FAULT_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "esc_protocol.h"

void FaultManager_Init(void);
void FaultManager_Update(uint16_t current_dA, uint16_t voltage_dV, int16_t temperature_dC);
void FaultManager_SetFault(esc_fault_code_t fault);
esc_fault_code_t FaultManager_GetFault(void);
bool FaultManager_HasFault(void);
void FaultManager_Clear(void);

#endif /* FAULT_MANAGER_H */
