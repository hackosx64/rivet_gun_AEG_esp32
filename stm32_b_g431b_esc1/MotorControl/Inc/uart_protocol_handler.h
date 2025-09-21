#ifndef UART_PROTOCOL_HANDLER_H
#define UART_PROTOCOL_HANDLER_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "esc_protocol.h"

void UARTProtocolHandler_Init(void);
void UARTProtocolHandler_StartReception(void);
void UARTProtocolHandler_OnRxComplete(void);
void UARTProtocolHandler_OnError(void);
void UARTProtocolHandler_OnTxComplete(void);
bool UARTProtocolHandler_SendFrame(esc_frame_type_t type, const void *payload, size_t payload_length);

#endif /* UART_PROTOCOL_HANDLER_H */
