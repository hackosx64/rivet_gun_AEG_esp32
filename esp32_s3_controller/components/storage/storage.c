#include "storage.h"
#include "esp_log.h"
#include "esp_spiffs.h"

static const char *TAG = "storage";
static const char *LOG_PATH = "/spiffs/session.csv";

esp_err_t storage_init(void)
{
    esp_vfs_spiffs_conf_t conf = {
        .base_path = "/spiffs",
        .partition_label = "storage",
        .max_files = 5,
        .format_if_mount_failed = true,
    };

    esp_err_t err = esp_vfs_spiffs_register(&conf);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to mount SPIFFS: %s", esp_err_to_name(err));
        return err;
    }

    size_t total = 0, used = 0;
    err = esp_spiffs_info(conf.partition_label, &total, &used);
    if (err == ESP_OK)
    {
        ESP_LOGI(TAG, "SPIFFS total=%zu, used=%zu", total, used);
    }
    else
    {
        ESP_LOGE(TAG, "esp_spiffs_info failed: %s", esp_err_to_name(err));
    }
    return ESP_OK;
}

const char *storage_get_log_path(void)
{
    return LOG_PATH;
}
