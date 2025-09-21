#include "esc_application.h"
#include "motor_controller.h"
#include "sensor_calibration.h"
#include "fault_manager.h"
#include "uart_protocol_handler.h"
#include "board_config.h"
#include "mc_api.h"
#include <string.h>

static esc_motor_state_t s_state = ESC_STATE_IDLE;
static esc_motor_state_t s_requested_state = ESC_STATE_IDLE;
static esc_command_limits_t s_limits;
static esc_command_sensors_t s_sensors = {0};
static uint32_t s_timestamp_ms = 0U;
static bool s_send_telemetry_now = true;
static bool s_tick_elapsed = false;

static void ESC_Application_ApplyLimits(const esc_command_limits_t *limits);
static void ESC_Application_HandleStart(const esc_command_start_t *start);
static void ESC_Application_HandleStop(void);
static void ESC_Application_HandleReverse(const esc_command_start_t *start);
static void ESC_Application_HandleSpeed(const esc_command_speed_t *speed);
static void ESC_Application_FillTelemetry(esc_telemetry_payload_t *payload);

void ESC_ApplicationInit(void)
{
    s_limits.max_current_dA = BOARD_CURRENT_HARD_LIMIT_DA;
    s_limits.current_soft_limit_start_dA = BOARD_CURRENT_SOFT_START_DA;
    s_limits.current_soft_limit_end_dA = BOARD_CURRENT_SOFT_END_DA;
    s_limits.max_bus_voltage_dV = BOARD_BUS_VOLTAGE_MAX_DV;
    s_limits.min_bus_voltage_dV = BOARD_BUS_VOLTAGE_MIN_DV;
    s_limits.max_temperature_dC = BOARD_TEMPERATURE_MAX_DC;
    s_limits.ramp_down_rpm_s = BOARD_DECELERATION_RAMP_RPM_S;
    s_state = ESC_STATE_IDLE;
    s_requested_state = ESC_STATE_IDLE;
    s_send_telemetry_now = true;
    s_timestamp_ms = HAL_GetTick();
}

void ESC_ApplicationProcess(void)
{
    if (FaultManager_HasFault())
    {
        s_state = ESC_STATE_FAULT;
    }
    else if (SensorCalibration_IsRunning())
    {
        s_state = ESC_STATE_CALIBRATING;
    }
    else if (MotorController_IsRunning())
    {
        s_state = (s_requested_state == ESC_STATE_RUNNING_REV) ? ESC_STATE_RUNNING_REV : ESC_STATE_RUNNING_FWD;
    }
    else if (s_state != ESC_STATE_BRAKING)
    {
        s_state = ESC_STATE_IDLE;
    }

    if (s_tick_elapsed)
    {
        s_tick_elapsed = false;
        esc_telemetry_payload_t telemetry = {0};
        ESC_Application_FillTelemetry(&telemetry);
        uint16_t current_abs = (uint16_t)((telemetry.phase_current_dA < 0) ? -telemetry.phase_current_dA : telemetry.phase_current_dA);
        FaultManager_Update(current_abs, telemetry.bus_voltage_dV, telemetry.temperature_dC);
        MotorController_ApplyDerating(current_abs);
        ESC_ApplicationSendTelemetry(false);
    }

    if (s_send_telemetry_now)
    {
        s_send_telemetry_now = false;
        ESC_ApplicationSendTelemetry(true);
    }
}

void ESC_ApplicationOn100msTick(void)
{
    s_tick_elapsed = true;
    s_timestamp_ms = HAL_GetTick();
}

void ESC_ApplicationOnCommand(const esc_frame_t *frame)
{
    if (frame == NULL || frame->header.type != ESC_FRAME_TYPE_COMMAND)
    {
        return;
    }

    if (frame->header.length == 0U)
    {
        return;
    }

    const uint8_t command_id = frame->payload[0];
    const uint8_t *payload = &frame->payload[1];

    switch (command_id)
    {
    case ESC_CMD_START:
        if (frame->header.length >= (1U + sizeof(esc_command_start_t)))
        {
            ESC_Application_HandleStart((const esc_command_start_t *)payload);
        }
        break;
    case ESC_CMD_STOP:
        ESC_Application_HandleStop();
        break;
    case ESC_CMD_REVERSE:
        if (frame->header.length >= (1U + sizeof(esc_command_start_t)))
        {
            ESC_Application_HandleReverse((const esc_command_start_t *)payload);
        }
        break;
    case ESC_CMD_SET_SPEED:
        if (frame->header.length >= (1U + sizeof(esc_command_speed_t)))
        {
            ESC_Application_HandleSpeed((const esc_command_speed_t *)payload);
        }
        break;
    case ESC_CMD_CALIBRATE_SENSORS:
        SensorCalibration_Request();
        s_state = ESC_STATE_CALIBRATING;
        s_send_telemetry_now = true;
        break;
    case ESC_CMD_REQUEST_STATUS:
        s_send_telemetry_now = true;
        break;
    case ESC_CMD_UPDATE_LIMITS:
        if (frame->header.length >= (1U + sizeof(esc_command_limits_t)))
        {
            ESC_Application_ApplyLimits((const esc_command_limits_t *)payload);
            s_send_telemetry_now = true;
        }
        break;
    case ESC_CMD_HEARTBEAT:
        /* respond with telemetry */
        s_send_telemetry_now = true;
        break;
    case ESC_CMD_SET_SENSORS_STATE:
        if (frame->header.length >= (1U + sizeof(esc_command_sensors_t)))
        {
            memcpy(&s_sensors, payload, sizeof(esc_command_sensors_t));
        }
        break;
    default:
        break;
    }
}

void ESC_ApplicationSendTelemetry(bool force_send)
{
    static uint32_t s_last_sent = 0U;
    const uint32_t now = HAL_GetTick();
    if (!force_send && (now - s_last_sent) < 100U)
    {
        return;
    }

    esc_telemetry_payload_t payload = {0};
    ESC_Application_FillTelemetry(&payload);
    (void)UARTProtocolHandler_SendFrame(ESC_FRAME_TYPE_TELEMETRY, &payload, sizeof(payload));
    s_last_sent = now;
}

static void ESC_Application_ApplyLimits(const esc_command_limits_t *limits)
{
    s_limits = *limits;
}

static void ESC_Application_HandleStart(const esc_command_start_t *start)
{
    motor_command_t command = {
        .target_speed_rpm = (start->rpm_target > BOARD_MAX_SPEED_RPM) ? BOARD_MAX_SPEED_RPM : start->rpm_target,
        .ramp_up_rpm_s = (start->ramp_up_rpm_s == 0U) ? BOARD_ACCELERATION_RAMP_RPM_S : start->ramp_up_rpm_s,
        .ramp_down_rpm_s = s_limits.ramp_down_rpm_s,
    };

    if (MotorController_Start(&command, MOTOR_DIRECTION_FORWARD))
    {
        s_requested_state = ESC_STATE_RUNNING_FWD;
        s_state = ESC_STATE_STARTING;
        s_send_telemetry_now = true;
        esc_ack_payload_t ack = {.result = 0U};
        (void)UARTProtocolHandler_SendFrame(ESC_FRAME_TYPE_ACK, &ack, sizeof(ack));
    }
}

static void ESC_Application_HandleStop(void)
{
    MotorController_Stop(true);
    s_state = ESC_STATE_BRAKING;
    s_requested_state = ESC_STATE_IDLE;
    s_send_telemetry_now = true;
    esc_ack_payload_t ack = {.result = 0U};
    (void)UARTProtocolHandler_SendFrame(ESC_FRAME_TYPE_ACK, &ack, sizeof(ack));
}

static void ESC_Application_HandleReverse(const esc_command_start_t *start)
{
    motor_command_t command = {
        .target_speed_rpm = (start->rpm_target > BOARD_MAX_SPEED_RPM) ? BOARD_MAX_SPEED_RPM : start->rpm_target,
        .ramp_up_rpm_s = (start->ramp_up_rpm_s == 0U) ? BOARD_ACCELERATION_RAMP_RPM_S : start->ramp_up_rpm_s,
        .ramp_down_rpm_s = s_limits.ramp_down_rpm_s,
    };

    if (MotorController_Reverse(&command))
    {
        s_requested_state = (s_requested_state == ESC_STATE_RUNNING_FWD) ? ESC_STATE_RUNNING_REV : ESC_STATE_RUNNING_FWD;
        s_state = ESC_STATE_BRAKING;
        s_send_telemetry_now = true;
        esc_ack_payload_t ack = {.result = 0U};
        (void)UARTProtocolHandler_SendFrame(ESC_FRAME_TYPE_ACK, &ack, sizeof(ack));
    }
}

static void ESC_Application_HandleSpeed(const esc_command_speed_t *speed)
{
    uint16_t rpm = (speed->rpm_target > BOARD_MAX_SPEED_RPM) ? BOARD_MAX_SPEED_RPM : speed->rpm_target;
    MotorController_UpdateSpeed(rpm);
    s_send_telemetry_now = true;
    esc_ack_payload_t ack = {.result = 0U};
    (void)UARTProtocolHandler_SendFrame(ESC_FRAME_TYPE_ACK, &ack, sizeof(ack));
}

static void ESC_Application_FillTelemetry(esc_telemetry_payload_t *payload)
{
    memset(payload, 0, sizeof(*payload));
    payload->timestamp_ms = s_timestamp_ms;
    payload->phase_current_dA = MC_GetAverageMotor1Current();
    payload->bus_voltage_dV = MC_GetBusVoltageMotor1();
    payload->mechanical_speed_rpm = MC_GetMecSpeedAverageMotor1();
    payload->temperature_dC = MC_GetAverageMotor1Temperature();
    payload->state = (uint8_t)s_state;
    payload->fault = (uint8_t)FaultManager_GetFault();
    payload->home_state = s_sensors.home_active;
    payload->rew_state = s_sensors.rew_active;
}

/* Weak definitions for optional MCSDK hooks */
__attribute__((weak)) int16_t MC_GetAverageMotor1Current(void)
{
    return 0;
}

__attribute__((weak)) uint16_t MC_GetBusVoltageMotor1(void)
{
    return 0;
}

__attribute__((weak)) int16_t MC_GetMecSpeedAverageMotor1(void)
{
    return 0;
}

__attribute__((weak)) int16_t MC_GetAverageMotor1Temperature(void)
{
    return 250;
}
