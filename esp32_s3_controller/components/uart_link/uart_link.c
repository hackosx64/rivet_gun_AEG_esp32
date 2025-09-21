#include "uart_link.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include <string.h>

#define UART_PORT           UART_NUM_1
#define UART_TX_PIN         GPIO_NUM_43
#define UART_RX_PIN         GPIO_NUM_44
#define UART_RX_BUFFER_SIZE 128

static const char *TAG = "uart_link";

static uart_link_telemetry_cb_t s_telem_cb = NULL;
static uart_link_ack_cb_t s_ack_cb = NULL;
static SemaphoreHandle_t s_tx_mutex = NULL;
static TaskHandle_t s_uart_task = NULL;
static uint8_t s_sequence = 0U;
static esc_command_id_t s_last_command = ESC_CMD_HEARTBEAT;

static void uart_link_task(void *arg);
static void uart_link_process_bytes(const uint8_t *data, size_t length);
static esp_err_t uart_link_send_command(esc_command_id_t command, const void *payload, size_t payload_len);

esp_err_t uart_link_init(void)
{
    uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    esp_err_t err = uart_driver_install(UART_PORT, UART_RX_BUFFER_SIZE * 2, 0, 0, NULL, 0);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "uart_driver_install failed: %s", esp_err_to_name(err));
        return err;
    }

    ESP_ERROR_CHECK(uart_param_config(UART_PORT, &uart_config));
    ESP_ERROR_CHECK(uart_set_pin(UART_PORT, UART_TX_PIN, UART_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    s_tx_mutex = xSemaphoreCreateMutex();
    if (s_tx_mutex == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    BaseType_t task_result = xTaskCreate(uart_link_task, "uart_link", 4096, NULL, 10, &s_uart_task);
    if (task_result != pdPASS)
    {
        return ESP_FAIL;
    }

    return ESP_OK;
}

void uart_link_register_telemetry_callback(uart_link_telemetry_cb_t cb)
{
    s_telem_cb = cb;
}

void uart_link_register_ack_callback(uart_link_ack_cb_t cb)
{
    s_ack_cb = cb;
}

esp_err_t uart_link_send_start(const app_config_t *config, bool reverse)
{
    if (config == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    esc_command_start_t start = {
        .rpm_target = config->target_speed_rpm,
        .ramp_up_rpm_s = config->acceleration_ramp_rpm_s,
    };
    return uart_link_send_command(reverse ? ESC_CMD_REVERSE : ESC_CMD_START, &start, sizeof(start));
}

esp_err_t uart_link_send_reverse(const app_config_t *config)
{
    return uart_link_send_start(config, true);
}

esp_err_t uart_link_send_stop(void)
{
    return uart_link_send_command(ESC_CMD_STOP, NULL, 0U);
}

esp_err_t uart_link_send_speed(uint16_t rpm)
{
    esc_command_speed_t speed = {
        .rpm_target = rpm,
    };
    return uart_link_send_command(ESC_CMD_SET_SPEED, &speed, sizeof(speed));
}

esp_err_t uart_link_request_status(void)
{
    return uart_link_send_command(ESC_CMD_REQUEST_STATUS, NULL, 0U);
}

esp_err_t uart_link_send_calibration(void)
{
    return uart_link_send_command(ESC_CMD_CALIBRATE_SENSORS, NULL, 0U);
}

esp_err_t uart_link_update_limits(const app_config_t *config)
{
    if (config == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    esc_command_limits_t limits = {
        .max_current_dA = config->max_current_dA,
        .current_soft_limit_start_dA = config->derate_start_current_dA,
        .current_soft_limit_end_dA = config->derate_end_current_dA,
        .max_bus_voltage_dV = config->max_voltage_dV,
        .min_bus_voltage_dV = config->min_voltage_dV,
        .max_temperature_dC = config->max_temperature_dC,
        .ramp_down_rpm_s = config->deceleration_ramp_rpm_s,
    };
    return uart_link_send_command(ESC_CMD_UPDATE_LIMITS, &limits, sizeof(limits));
}

void uart_link_set_sensor_state(bool home_active, bool rew_active)
{
    esc_command_sensors_t sensors = {
        .home_active = home_active ? 1U : 0U,
        .rew_active = rew_active ? 1U : 0U,
    };
    (void)uart_link_send_command(ESC_CMD_SET_SENSORS_STATE, &sensors, sizeof(sensors));
}

static esp_err_t uart_link_send_command(esc_command_id_t command, const void *payload, size_t payload_len)
{
    uint8_t frame_buffer[sizeof(esc_frame_t)] = {0};
    uint8_t payload_buffer[ESC_MAX_PAYLOAD_SIZE] = {0};
    size_t command_length = 1U + payload_len;

    if (command_length > ESC_MAX_PAYLOAD_SIZE)
    {
        return ESP_ERR_INVALID_SIZE;
    }

    payload_buffer[0] = (uint8_t)command;
    if (payload_len > 0U && payload != NULL)
    {
        memcpy(&payload_buffer[1], payload, payload_len);
    }

    size_t frame_length = esc_protocol_encode(frame_buffer, ESC_FRAME_TYPE_COMMAND, s_sequence++, payload_buffer, command_length);
    if (frame_length == 0U)
    {
        return ESP_FAIL;
    }

    if (s_tx_mutex != NULL)
    {
        xSemaphoreTake(s_tx_mutex, portMAX_DELAY);
    }
    int written = uart_write_bytes(UART_PORT, (const char *)frame_buffer, frame_length);
    if (s_tx_mutex != NULL)
    {
        xSemaphoreGive(s_tx_mutex);
    }

    if (written != (int)frame_length)
    {
        return ESP_FAIL;
    }

    s_last_command = command;
    return ESP_OK;
}

static void uart_link_task(void *arg)
{
    (void)arg;
    uint8_t buffer[UART_RX_BUFFER_SIZE];
    while (true)
    {
        int len = uart_read_bytes(UART_PORT, buffer, sizeof(buffer), pdMS_TO_TICKS(20));
        if (len > 0)
        {
            uart_link_process_bytes(buffer, (size_t)len);
        }
        else
        {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
}

static void uart_link_process_bytes(const uint8_t *data, size_t length)
{
    static uint8_t stream[UART_RX_BUFFER_SIZE];
    static size_t stream_length = 0U;

    if ((stream_length + length) > sizeof(stream))
    {
        stream_length = 0U;
    }

    memcpy(&stream[stream_length], data, length);
    stream_length += length;

    size_t index = 0U;
    while (stream_length - index >= sizeof(esc_frame_header_t))
    {
        const esc_frame_header_t *header = (const esc_frame_header_t *)&stream[index];
        if (header->preamble1 != ESC_FRAME_PREAMBLE_1 || header->preamble2 != ESC_FRAME_PREAMBLE_2)
        {
            index++;
            continue;
        }

        size_t total_length = sizeof(esc_frame_header_t) + header->length + sizeof(uint16_t);
        if ((stream_length - index) < total_length)
        {
            break;
        }

        esc_frame_t frame = {0};
        memcpy(&frame, &stream[index], total_length);
        if (esc_protocol_validate(&frame))
        {
            if (frame.header.type == ESC_FRAME_TYPE_TELEMETRY && s_telem_cb != NULL)
            {
                esc_telemetry_payload_t payload = {0};
                memcpy(&payload, frame.payload, sizeof(payload));
                s_telem_cb(&payload);
            }
            else if (frame.header.type == ESC_FRAME_TYPE_ACK && s_ack_cb != NULL)
            {
                bool success = true;
                if (frame.header.length >= sizeof(esc_ack_payload_t))
                {
                    const esc_ack_payload_t *ack = (const esc_ack_payload_t *)frame.payload;
                    success = (ack->result == 0U);
                }
                s_ack_cb(s_last_command, success);
            }
        }

        index += total_length;
    }

    if (index > 0U)
    {
        memmove(stream, &stream[index], stream_length - index);
        stream_length -= index;
    }
}
