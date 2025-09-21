#include "uart_protocol_handler.h"
#include "esc_application.h"
#include "main.h"
#include <string.h>

#define UART_RX_BUFFER_SIZE 128U

static uint8_t s_rx_dma_buffer[UART_RX_BUFFER_SIZE];
static uint8_t s_rx_stream[UART_RX_BUFFER_SIZE];
static size_t s_rx_stream_length = 0U;
static uint8_t s_tx_buffer[sizeof(esc_frame_t)];
static uint8_t s_tx_sequence = 0U;
static bool s_tx_busy = false;

static void UARTProtocolHandler_ProcessStream(const uint8_t *data, size_t length);

void UARTProtocolHandler_Init(void)
{
    s_rx_stream_length = 0U;
    s_tx_sequence = 0U;
    s_tx_busy = false;
}

void UARTProtocolHandler_StartReception(void)
{
    HAL_UARTEx_ReceiveToIdle_DMA(&huart1, s_rx_dma_buffer, sizeof(s_rx_dma_buffer));
    __HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
}

void UARTProtocolHandler_OnRxComplete(void)
{
    /* Not used when ReceiveToIdle is active */
}

void UARTProtocolHandler_OnError(void)
{
    HAL_UART_DMAStop(&huart1);
    UARTProtocolHandler_StartReception();
}

void UARTProtocolHandler_OnTxComplete(void)
{
    s_tx_busy = false;
}

bool UARTProtocolHandler_SendFrame(esc_frame_type_t type, const void *payload, size_t payload_length)
{
    if (payload_length > ESC_MAX_PAYLOAD_SIZE)
    {
        return false;
    }

    if (s_tx_busy)
    {
        return false;
    }

    size_t frame_length = esc_protocol_encode(s_tx_buffer, type, s_tx_sequence++, payload, payload_length);
    if (frame_length == 0U)
    {
        return false;
    }

    if (HAL_UART_Transmit_DMA(&huart1, s_tx_buffer, frame_length) != HAL_OK)
    {
        s_tx_busy = false;
        return false;
    }

    s_tx_busy = true;
    return true;
}

static void UARTProtocolHandler_ProcessStream(const uint8_t *data, size_t length)
{
    if (length == 0U)
    {
        return;
    }

    if ((s_rx_stream_length + length) > sizeof(s_rx_stream))
    {
        s_rx_stream_length = 0U;
    }

    memcpy(&s_rx_stream[s_rx_stream_length], data, length);
    s_rx_stream_length += length;

    size_t index = 0U;
    while (s_rx_stream_length - index >= sizeof(esc_frame_header_t))
    {
        const esc_frame_header_t *header = (const esc_frame_header_t *)&s_rx_stream[index];
        if (header->preamble1 != ESC_FRAME_PREAMBLE_1 || header->preamble2 != ESC_FRAME_PREAMBLE_2)
        {
            index++;
            continue;
        }

        const size_t total_length = sizeof(esc_frame_header_t) + header->length + sizeof(uint16_t);
        if ((s_rx_stream_length - index) < total_length)
        {
            break;
        }

        esc_frame_t frame = {0};
        memcpy(&frame, &s_rx_stream[index], total_length);
        if (esc_protocol_validate(&frame))
        {
            ESC_ApplicationOnCommand(&frame);
        }

        index += total_length;
    }

    if (index > 0U)
    {
        memmove(s_rx_stream, &s_rx_stream[index], s_rx_stream_length - index);
        s_rx_stream_length -= index;
    }
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    if (huart->Instance == USART1)
    {
        UARTProtocolHandler_ProcessStream(s_rx_dma_buffer, Size);
        UARTProtocolHandler_StartReception();
    }
}
