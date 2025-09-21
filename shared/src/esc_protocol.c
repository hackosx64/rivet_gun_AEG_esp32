#include "esc_protocol.h"

uint16_t esc_crc16(const uint8_t *data, size_t length)
{
    uint16_t crc = 0xFFFFU;
    for (size_t i = 0; i < length; ++i)
    {
        crc ^= (uint16_t)data[i] << 8U;
        for (uint8_t j = 0; j < 8U; ++j)
        {
            if ((crc & 0x8000U) != 0U)
            {
                crc = (uint16_t)((crc << 1U) ^ 0x1021U);
            }
            else
            {
                crc <<= 1U;
            }
        }
    }
    return crc;
}

bool esc_protocol_validate(const esc_frame_t *frame)
{
    if (frame == NULL)
    {
        return false;
    }

    if (frame->header.preamble1 != ESC_FRAME_PREAMBLE_1 ||
        frame->header.preamble2 != ESC_FRAME_PREAMBLE_2)
    {
        return false;
    }

    if (frame->header.version != ESC_FRAME_VERSION)
    {
        return false;
    }

    if (frame->header.length > ESC_MAX_PAYLOAD_SIZE)
    {
        return false;
    }

    const size_t frame_length = sizeof(esc_frame_header_t) + frame->header.length;
    const uint16_t crc = esc_crc16((const uint8_t *)frame, frame_length);
    const uint16_t frame_crc = frame->crc;

    return crc == frame_crc;
}

size_t esc_protocol_encode(uint8_t *buffer, esc_frame_type_t type, uint8_t sequence,
                           const void *payload, size_t payload_length)
{
    if (buffer == NULL || payload_length > ESC_MAX_PAYLOAD_SIZE)
    {
        return 0U;
    }

    esc_frame_t *frame = (esc_frame_t *)buffer;
    frame->header.preamble1 = ESC_FRAME_PREAMBLE_1;
    frame->header.preamble2 = ESC_FRAME_PREAMBLE_2;
    frame->header.version = ESC_FRAME_VERSION;
    frame->header.type = (uint8_t)type;
    frame->header.length = (uint8_t)payload_length;
    frame->header.sequence = sequence;

    if (payload_length > 0U && payload != NULL)
    {
        for (size_t i = 0; i < payload_length; ++i)
        {
            frame->payload[i] = ((const uint8_t *)payload)[i];
        }
    }

    const size_t frame_length = sizeof(esc_frame_header_t) + payload_length;
    frame->crc = esc_crc16((const uint8_t *)frame, frame_length);

    return frame_length + sizeof(uint16_t);
}
