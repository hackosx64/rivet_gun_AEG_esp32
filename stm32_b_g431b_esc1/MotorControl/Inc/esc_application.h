#ifndef ESC_APPLICATION_H
#define ESC_APPLICATION_H

#include <stdint.h>
#include <stdbool.h>
#include "esc_protocol.h"

void ESC_ApplicationInit(void);
void ESC_ApplicationProcess(void);
void ESC_ApplicationOn100msTick(void);
void ESC_ApplicationOnCommand(const esc_frame_t *frame);
void ESC_ApplicationSendTelemetry(bool force_send);

#endif /* ESC_APPLICATION_H */
