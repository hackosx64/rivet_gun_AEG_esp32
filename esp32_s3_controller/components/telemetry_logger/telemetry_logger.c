#include "telemetry_logger.h"
#include "storage.h"
#include "esp_log.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

static const char *TAG = "telemetry_logger";

static esc_telemetry_payload_t *s_entries = NULL;
static size_t s_capacity = 0U;
static size_t s_count = 0U;
static size_t s_head = 0U;
static bool s_enabled = true;

static void telemetry_logger_allocate(size_t capacity)
{
    if (capacity == 0U)
    {
        return;
    }

    esc_telemetry_payload_t *buffer = calloc(capacity, sizeof(esc_telemetry_payload_t));
    if (buffer == NULL)
    {
        ESP_LOGE(TAG, "Failed to allocate telemetry buffer");
        return;
    }

    free(s_entries);
    s_entries = buffer;
    s_capacity = capacity;
    s_count = 0U;
    s_head = 0U;
}

esp_err_t telemetry_logger_init(const app_config_t *config)
{
    if (config == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    telemetry_logger_allocate(config->log_capacity);
    s_enabled = config->log_enabled;
    return ESP_OK;
}

void telemetry_logger_update_config(const app_config_t *config)
{
    if (config == NULL)
    {
        return;
    }

    if (s_capacity != config->log_capacity)
    {
        telemetry_logger_allocate(config->log_capacity);
    }
    s_enabled = config->log_enabled;
}

void telemetry_logger_append(const esc_telemetry_payload_t *telemetry)
{
    if (!s_enabled || telemetry == NULL || s_capacity == 0U)
    {
        return;
    }

    s_entries[s_head] = *telemetry;
    s_head = (s_head + 1U) % s_capacity;
    if (s_count < s_capacity)
    {
        s_count++;
    }
}

esp_err_t telemetry_logger_flush_to_csv(const char *path)
{
    if (path == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    FILE *fp = fopen(path, "w");
    if (fp == NULL)
    {
        ESP_LOGE(TAG, "Failed to open %s", path);
        return ESP_FAIL;
    }

    fprintf(fp, "timestamp_ms,current_dA,voltage_dV,speed_rpm,temp_dC,state,fault,home,rew\n");
    if (s_entries != NULL && s_count > 0U)
    {
        size_t start = (s_count == s_capacity) ? s_head : 0U;
        for (size_t i = 0; i < s_count; ++i)
        {
            size_t index = (start + i) % s_capacity;
            const esc_telemetry_payload_t *entry = &s_entries[index];
            fprintf(fp, "%" PRIu32 ",%d,%u,%d,%d,%u,%u,%u,%u\n",
                    entry->timestamp_ms,
                    entry->phase_current_dA,
                    entry->bus_voltage_dV,
                    entry->mechanical_speed_rpm,
                    entry->temperature_dC,
                    entry->state,
                    entry->fault,
                    entry->home_state,
                    entry->rew_state);
        }
    }

    fclose(fp);
    return ESP_OK;
}

size_t telemetry_logger_get_count(void)
{
    return s_count;
}

void telemetry_logger_clear(void)
{
    if (s_entries != NULL)
    {
        memset(s_entries, 0, s_capacity * sizeof(esc_telemetry_payload_t));
    }
    s_count = 0U;
    s_head = 0U;
}
