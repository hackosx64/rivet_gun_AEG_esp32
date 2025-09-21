#include "web_server.h"
#include "storage.h"
#include "telemetry_logger.h"
#include "uart_link.h"
#include "led_status.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "cJSON.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

static const char *TAG = "web";
static httpd_handle_t s_httpd = NULL;
static app_config_t s_config_cache = {0};
static control_state_t s_state_cache = CONTROL_STATE_IDLE;
static esc_telemetry_payload_t s_telem_cache = {0};
static bool s_telem_valid = false;
static SemaphoreHandle_t s_mutex = NULL;
static bool s_wifi_initialized = false;
static bool s_ap_enabled = false;
static esp_netif_t *s_wifi_netif = NULL;

static void web_lock(void)
{
    if (s_mutex != NULL)
    {
        xSemaphoreTake(s_mutex, portMAX_DELAY);
    }
}

static void web_unlock(void)
{
    if (s_mutex != NULL)
    {
        xSemaphoreGive(s_mutex);
    }
}

static const char *state_to_string(control_state_t state)
{
    switch (state)
    {
    case CONTROL_STATE_IDLE:
        return "IDLE";
    case CONTROL_STATE_STARTING_FORWARD:
        return "STARTING_FORWARD";
    case CONTROL_STATE_RUNNING_FORWARD:
        return "RUNNING_FORWARD";
    case CONTROL_STATE_BRAKING_TO_REVERSE:
        return "BRAKING_TO_REVERSE";
    case CONTROL_STATE_RUNNING_REVERSE:
        return "RUNNING_REVERSE";
    case CONTROL_STATE_BRAKING_TO_IDLE:
        return "BRAKING_TO_IDLE";
    case CONTROL_STATE_FAULT:
        return "FAULT";
    default:
        return "UNKNOWN";
    }
}

static cJSON *config_to_json(const app_config_t *config)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddNumberToObject(root, "target_speed_rpm", config->target_speed_rpm);
    cJSON_AddNumberToObject(root, "max_speed_rpm", config->max_speed_rpm);
    cJSON_AddNumberToObject(root, "acceleration_ramp_rpm_s", config->acceleration_ramp_rpm_s);
    cJSON_AddNumberToObject(root, "deceleration_ramp_rpm_s", config->deceleration_ramp_rpm_s);
    cJSON_AddNumberToObject(root, "load_current_threshold_dA", config->load_current_threshold_dA);
    cJSON_AddNumberToObject(root, "drop_current_threshold_dA", config->drop_current_threshold_dA);
    cJSON_AddNumberToObject(root, "drop_detection_delay_ms", config->drop_detection_delay_ms);
    cJSON_AddNumberToObject(root, "reverse_delay_ms", config->reverse_delay_ms);
    cJSON_AddNumberToObject(root, "forced_stop_timeout_ms", config->forced_stop_timeout_ms);
    cJSON_AddNumberToObject(root, "max_voltage_dV", config->max_voltage_dV);
    cJSON_AddNumberToObject(root, "min_voltage_dV", config->min_voltage_dV);
    cJSON_AddNumberToObject(root, "max_temperature_dC", config->max_temperature_dC);
    cJSON_AddNumberToObject(root, "max_current_dA", config->max_current_dA);
    cJSON_AddNumberToObject(root, "derate_start_current_dA", config->derate_start_current_dA);
    cJSON_AddNumberToObject(root, "derate_end_current_dA", config->derate_end_current_dA);
    cJSON_AddNumberToObject(root, "log_capacity", config->log_capacity);
    cJSON_AddBoolToObject(root, "log_enabled", config->log_enabled);
    cJSON_AddBoolToObject(root, "wifi_sta_enabled", config->wifi_sta_enabled);
    cJSON_AddStringToObject(root, "wifi_sta_ssid", config->wifi_sta_ssid);
    return root;
}

static esp_err_t send_json_response(httpd_req_t *req, cJSON *json)
{
    char *response = cJSON_PrintUnformatted(json);
    if (response == NULL)
    {
        cJSON_Delete(json);
        return ESP_ERR_NO_MEM;
    }
    httpd_resp_set_type(req, "application/json");
    esp_err_t result = httpd_resp_sendstr(req, response);
    free(response);
    cJSON_Delete(json);
    return result;
}

static esp_err_t handle_root(httpd_req_t *req)
{
    FILE *fp = fopen("/spiffs/index.html", "r");
    if (fp == NULL)
    {
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "index.html not found");
        return ESP_FAIL;
    }

    char buffer[512];
    httpd_resp_set_type(req, "text/html");
    size_t read_bytes;
    while ((read_bytes = fread(buffer, 1, sizeof(buffer), fp)) > 0)
    {
        if (httpd_resp_send_chunk(req, buffer, read_bytes) != ESP_OK)
        {
            fclose(fp);
            httpd_resp_sendstr_chunk(req, NULL);
            return ESP_FAIL;
        }
    }
    fclose(fp);
    return httpd_resp_sendstr_chunk(req, NULL);
}

static esp_err_t handle_config_get(httpd_req_t *req)
{
    web_lock();
    cJSON *json = config_to_json(&s_config_cache);
    web_unlock();
    return send_json_response(req, json);
}

static bool json_to_config(const cJSON *json, app_config_t *config)
{
    if (!cJSON_IsObject(json))
    {
        return false;
    }

    app_config_t new_config = *config;
#define UPDATE_UINT(name)                                 \
    do                                                    \
    {                                                     \
        const cJSON *item = cJSON_GetObjectItem(json, #name); \
        if (cJSON_IsNumber(item))                         \
        {                                                 \
            new_config.name = (uint16_t)item->valuedouble; \
        }                                                 \
    } while (0)
    UPDATE_UINT(target_speed_rpm);
    UPDATE_UINT(max_speed_rpm);
    UPDATE_UINT(acceleration_ramp_rpm_s);
    UPDATE_UINT(deceleration_ramp_rpm_s);
    UPDATE_UINT(load_current_threshold_dA);
    UPDATE_UINT(drop_current_threshold_dA);
    UPDATE_UINT(drop_detection_delay_ms);
    UPDATE_UINT(reverse_delay_ms);
    UPDATE_UINT(forced_stop_timeout_ms);
    UPDATE_UINT(max_voltage_dV);
    UPDATE_UINT(min_voltage_dV);
    UPDATE_UINT(max_temperature_dC);
    UPDATE_UINT(max_current_dA);
    UPDATE_UINT(derate_start_current_dA);
    UPDATE_UINT(derate_end_current_dA);
    UPDATE_UINT(log_capacity);
#undef UPDATE_UINT

    const cJSON *log_enabled = cJSON_GetObjectItem(json, "log_enabled");
    if (cJSON_IsBool(log_enabled))
    {
        new_config.log_enabled = cJSON_IsTrue(log_enabled);
    }

    const cJSON *wifi_enabled = cJSON_GetObjectItem(json, "wifi_sta_enabled");
    if (cJSON_IsBool(wifi_enabled))
    {
        new_config.wifi_sta_enabled = cJSON_IsTrue(wifi_enabled);
    }

    const cJSON *ssid = cJSON_GetObjectItem(json, "wifi_sta_ssid");
    if (cJSON_IsString(ssid) && ssid->valuestring != NULL)
    {
        strlcpy(new_config.wifi_sta_ssid, ssid->valuestring, sizeof(new_config.wifi_sta_ssid));
    }

    const cJSON *pwd = cJSON_GetObjectItem(json, "wifi_sta_password");
    if (cJSON_IsString(pwd) && pwd->valuestring != NULL)
    {
        strlcpy(new_config.wifi_sta_password, pwd->valuestring, sizeof(new_config.wifi_sta_password));
    }

    *config = new_config;
    return true;
}

static esp_err_t handle_config_post(httpd_req_t *req)
{
    int total = req->content_len;
    char *buffer = calloc(1, total + 1);
    if (buffer == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    int received = httpd_req_recv(req, buffer, total);
    if (received <= 0)
    {
        free(buffer);
        return ESP_FAIL;
    }

    cJSON *json = cJSON_Parse(buffer);
    free(buffer);
    if (json == NULL)
    {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }

    web_lock();
    app_config_t new_config = s_config_cache;
    bool ok = json_to_config(json, &new_config);
    web_unlock();
    cJSON_Delete(json);

    if (!ok)
    {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid config payload");
        return ESP_FAIL;
    }

    if (config_manager_save(&new_config) == ESP_OK)
    {
        telemetry_logger_update_config(&new_config);
        control_logic_update_config(&new_config);
        uart_link_update_limits(&new_config);
        web_server_update_config(&new_config);
        cJSON *response = cJSON_CreateObject();
        cJSON_AddStringToObject(response, "status", "ok");
        return send_json_response(req, response);
    }

    httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to save config");
    return ESP_FAIL;
}

static esp_err_t handle_state_get(httpd_req_t *req)
{
    web_lock();
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "state", state_to_string(s_state_cache));
    if (s_telem_valid)
    {
        cJSON *t = cJSON_CreateObject();
        cJSON_AddNumberToObject(t, "timestamp_ms", s_telem_cache.timestamp_ms);
        cJSON_AddNumberToObject(t, "current_dA", s_telem_cache.phase_current_dA);
        cJSON_AddNumberToObject(t, "voltage_dV", s_telem_cache.bus_voltage_dV);
        cJSON_AddNumberToObject(t, "speed_rpm", s_telem_cache.mechanical_speed_rpm);
        cJSON_AddNumberToObject(t, "temperature_dC", s_telem_cache.temperature_dC);
        cJSON_AddNumberToObject(t, "fault", s_telem_cache.fault);
        cJSON_AddNumberToObject(t, "home", s_telem_cache.home_state);
        cJSON_AddNumberToObject(t, "rew", s_telem_cache.rew_state);
        cJSON_AddItemToObject(root, "telemetry", t);
    }
    else
    {
        cJSON_AddNullToObject(root, "telemetry");
    }
    web_unlock();
    return send_json_response(req, root);
}

static esp_err_t handle_control_post(httpd_req_t *req)
{
    int total = req->content_len;
    char *buffer = calloc(1, total + 1);
    if (buffer == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    int received = httpd_req_recv(req, buffer, total);
    if (received <= 0)
    {
        free(buffer);
        return ESP_FAIL;
    }

    cJSON *json = cJSON_Parse(buffer);
    free(buffer);
    if (json == NULL)
    {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }

    const cJSON *cmd = cJSON_GetObjectItem(json, "command");
    if (!cJSON_IsString(cmd) || cmd->valuestring == NULL)
    {
        cJSON_Delete(json);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing command");
        return ESP_FAIL;
    }

    esp_err_t err = ESP_OK;
    if (strcmp(cmd->valuestring, "start_forward") == 0)
    {
        err = uart_link_send_start(&s_config_cache, false);
    }
    else if (strcmp(cmd->valuestring, "start_reverse") == 0)
    {
        err = uart_link_send_reverse(&s_config_cache);
    }
    else if (strcmp(cmd->valuestring, "stop") == 0)
    {
        err = uart_link_send_stop();
    }
    else if (strcmp(cmd->valuestring, "calibrate") == 0)
    {
        err = uart_link_send_calibration();
    }
    else if (strcmp(cmd->valuestring, "status") == 0)
    {
        err = uart_link_request_status();
    }
    else
    {
        err = ESP_ERR_INVALID_ARG;
    }

    cJSON_Delete(json);

    if (err != ESP_OK)
    {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Command failed");
        return ESP_FAIL;
    }

    cJSON *response = cJSON_CreateObject();
    cJSON_AddStringToObject(response, "status", "ok");
    return send_json_response(req, response);
}

static esp_err_t handle_log_get(httpd_req_t *req)
{
    const char *path = storage_get_log_path();
    telemetry_logger_flush_to_csv(path);

    FILE *fp = fopen(path, "r");
    if (fp == NULL)
    {
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "log not found");
        return ESP_FAIL;
    }

    httpd_resp_set_type(req, "text/csv");
    httpd_resp_set_hdr(req, "Content-Disposition", "attachment; filename=telemetry.csv");

    char buffer[512];
    size_t read_bytes;
    while ((read_bytes = fread(buffer, 1, sizeof(buffer), fp)) > 0)
    {
        if (httpd_resp_send_chunk(req, buffer, read_bytes) != ESP_OK)
        {
            fclose(fp);
            httpd_resp_sendstr_chunk(req, NULL);
            return ESP_FAIL;
        }
    }
    fclose(fp);
    return httpd_resp_sendstr_chunk(req, NULL);
}

static void web_register_handlers(void)
{
    const httpd_uri_t root_uri = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = handle_root,
    };
    httpd_register_uri_handler(s_httpd, &root_uri);

    const httpd_uri_t config_get = {
        .uri = "/api/config",
        .method = HTTP_GET,
        .handler = handle_config_get,
    };
    httpd_register_uri_handler(s_httpd, &config_get);

    const httpd_uri_t config_post = {
        .uri = "/api/config",
        .method = HTTP_POST,
        .handler = handle_config_post,
    };
    httpd_register_uri_handler(s_httpd, &config_post);

    const httpd_uri_t state_get = {
        .uri = "/api/state",
        .method = HTTP_GET,
        .handler = handle_state_get,
    };
    httpd_register_uri_handler(s_httpd, &state_get);

    const httpd_uri_t control_post = {
        .uri = "/api/control",
        .method = HTTP_POST,
        .handler = handle_control_post,
    };
    httpd_register_uri_handler(s_httpd, &control_post);

    const httpd_uri_t log_get = {
        .uri = "/api/log",
        .method = HTTP_GET,
        .handler = handle_log_get,
    };
    httpd_register_uri_handler(s_httpd, &log_get);
}

esp_err_t web_server_start(const app_config_t *config)
{
    if (config == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    if (s_mutex == NULL)
    {
        s_mutex = xSemaphoreCreateMutex();
        if (s_mutex == NULL)
        {
            return ESP_ERR_NO_MEM;
        }
    }

    s_config_cache = *config;
    s_state_cache = CONTROL_STATE_IDLE;
    s_telem_valid = false;

    if (!s_wifi_initialized)
    {
        ESP_ERROR_CHECK(esp_netif_init());
        ESP_ERROR_CHECK(esp_event_loop_create_default());
        s_wifi_netif = esp_netif_create_default_wifi_ap();
        wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
        ESP_ERROR_CHECK(esp_wifi_init(&cfg));
        s_wifi_initialized = true;
    }

    httpd_config_t httpd_config = HTTPD_DEFAULT_CONFIG();
    httpd_config.core_id = tskNO_AFFINITY;
    if (httpd_start(&s_httpd, &httpd_config) != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to start httpd");
        return ESP_FAIL;
    }

    web_register_handlers();
    return ESP_OK;
}

void web_server_update_config(const app_config_t *config)
{
    if (config == NULL)
    {
        return;
    }
    web_lock();
    s_config_cache = *config;
    web_unlock();
}

void web_server_update_state(control_state_t state)
{
    web_lock();
    s_state_cache = state;
    web_unlock();
}

void web_server_update_telemetry(const esc_telemetry_payload_t *telemetry)
{
    if (telemetry == NULL)
    {
        return;
    }
    web_lock();
    s_telem_cache = *telemetry;
    s_telem_valid = true;
    web_unlock();
}

void web_server_enable_ap_mode(bool enable)
{
    if (!s_wifi_initialized)
    {
        ESP_LOGW(TAG, "Wi-Fi not initialized");
        return;
    }

    if (enable)
    {
        if (!s_ap_enabled)
        {
            wifi_config_t ap_config = {
                .ap = {
                    .ssid = "rivet_aeg",
                    .ssid_len = 0,
                    .channel = 1,
                    .password = "12345678",
                    .max_connection = 4,
                    .authmode = WIFI_AUTH_WPA_WPA2_PSK,
                },
            };
            if (strlen((const char *)ap_config.ap.password) == 0)
            {
                ap_config.ap.authmode = WIFI_AUTH_OPEN;
            }
            ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
            ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_config));
            ESP_ERROR_CHECK(esp_wifi_start());
            s_ap_enabled = true;
            ESP_LOGI(TAG, "Wi-Fi AP enabled");
        }
    }
    else
    {
        if (s_ap_enabled)
        {
            ESP_ERROR_CHECK(esp_wifi_stop());
            s_ap_enabled = false;
            ESP_LOGI(TAG, "Wi-Fi AP disabled");
        }
    }
}
