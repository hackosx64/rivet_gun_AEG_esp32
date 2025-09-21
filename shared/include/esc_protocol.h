#ifndef ESC_PROTOCOL_H
#define ESC_PROTOCOL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define ESC_FRAME_PREAMBLE_1 0xA5U
#define ESC_FRAME_PREAMBLE_2 0x5AU
#define ESC_FRAME_VERSION    0x01U

#define ESC_MAX_PAYLOAD_SIZE 64U

typedef enum
{
    ESC_FRAME_TYPE_COMMAND   = 0x01U,
    ESC_FRAME_TYPE_TELEMETRY = 0x02U,
    ESC_FRAME_TYPE_ACK       = 0x03U,
    ESC_FRAME_TYPE_CONFIG    = 0x04U,
    ESC_FRAME_TYPE_LOG       = 0x05U
} esc_frame_type_t;

typedef enum
{
    ESC_CMD_START             = 0x01U,
    ESC_CMD_STOP              = 0x02U,
    ESC_CMD_REVERSE           = 0x03U,
    ESC_CMD_SET_SPEED         = 0x04U,
    ESC_CMD_CALIBRATE_SENSORS = 0x05U,
    ESC_CMD_REQUEST_STATUS    = 0x06U,
    ESC_CMD_UPDATE_LIMITS     = 0x07U,
    ESC_CMD_HEARTBEAT         = 0x08U,
    ESC_CMD_SET_SENSORS_STATE = 0x09U
} esc_command_id_t;

typedef enum
{
    ESC_STATE_IDLE = 0,
    ESC_STATE_STARTING,
    ESC_STATE_RUNNING_FWD,
    ESC_STATE_RUNNING_REV,
    ESC_STATE_BRAKING,
    ESC_STATE_CALIBRATING,
    ESC_STATE_FAULT
} esc_motor_state_t;

typedef enum
{
    ESC_FAULT_NONE           = 0x00U,
    ESC_FAULT_OVERCURRENT    = 0x01U,
    ESC_FAULT_OVERVOLTAGE    = 0x02U,
    ESC_FAULT_UNDERVOLTAGE   = 0x03U,
    ESC_FAULT_OVERTEMPERATURE= 0x04U,
    ESC_FAULT_COMMUNICATION  = 0x05U,
    ESC_FAULT_SENSOR         = 0x06U
} esc_fault_code_t;

typedef struct __attribute__((packed))
{
    uint16_t rpm_target;      /**< Requested electrical speed in RPM. */
    uint16_t ramp_up_rpm_s;   /**< Requested acceleration ramp rate (RPM/s). */
} esc_command_start_t;

typedef struct __attribute__((packed))
{
    uint16_t rpm_target;      /**< New steady-state speed. */
} esc_command_speed_t;

typedef struct __attribute__((packed))
{
    uint16_t max_current_dA;   /**< Maximum RMS phase current in 0.1 A units. */
    uint16_t current_soft_limit_start_dA; /**< Current level where derating begins (0.1 A). */
    uint16_t current_soft_limit_end_dA;   /**< Current level where derating reaches floor (0.1 A). */
    uint16_t max_bus_voltage_dV;          /**< Maximum DC bus voltage in 0.1 V. */
    uint16_t min_bus_voltage_dV;          /**< Minimum DC bus voltage in 0.1 V. */
    uint16_t max_temperature_dC;          /**< Maximum stator temperature in 0.1 °C. */
    uint16_t ramp_down_rpm_s;             /**< Deceleration ramp rate in RPM/s. */
} esc_command_limits_t;

typedef struct __attribute__((packed))
{
    uint8_t home_active; /**< 1 when reed sensor HOME is active. */
    uint8_t rew_active;  /**< 1 when reed sensor REW is active. */
    uint8_t reserved[2];
} esc_command_sensors_t;

typedef struct __attribute__((packed))
{
    uint8_t result; /**< 0 success, otherwise error code. */
} esc_ack_payload_t;

typedef struct __attribute__((packed))
{
    uint32_t timestamp_ms;     /**< Local timestamp in milliseconds. */
    int16_t  phase_current_dA; /**< Average motor current in 0.1 A units. */
    uint16_t bus_voltage_dV;   /**< DC bus voltage in 0.1 V. */
    int16_t  mechanical_speed_rpm; /**< Mechanical speed in RPM. */
    int16_t  temperature_dC;       /**< Motor temperature in 0.1 °C. */
    uint8_t  state;            /**< esc_motor_state_t. */
    uint8_t  fault;            /**< esc_fault_code_t. */
    uint8_t  home_state;       /**< Forward reed switch state. */
    uint8_t  rew_state;        /**< Reverse reed switch state. */
} esc_telemetry_payload_t;

typedef struct __attribute__((packed))
{
    uint8_t  preamble1;
    uint8_t  preamble2;
    uint8_t  version;
    uint8_t  type;     /**< esc_frame_type_t */
    uint8_t  length;   /**< Payload length in bytes */
    uint8_t  sequence; /**< Rolling sequence counter */
} esc_frame_header_t;

typedef struct __attribute__((packed))
{
    esc_frame_header_t header;
    uint8_t payload[ESC_MAX_PAYLOAD_SIZE];
    uint16_t crc; /**< CCITT-16 */
} esc_frame_t;

uint16_t esc_crc16(const uint8_t *data, size_t length);
bool esc_protocol_validate(const esc_frame_t *frame);
size_t esc_protocol_encode(uint8_t *buffer, esc_frame_type_t type, uint8_t sequence,
                           const void *payload, size_t payload_length);

#ifdef __cplusplus
}
#endif

#endif /* ESC_PROTOCOL_H */
