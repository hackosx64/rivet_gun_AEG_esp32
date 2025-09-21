idf_component_register(SRCS "web_server.c"
                       INCLUDE_DIRS "include"
                       REQUIRES esp_http_server nvs_flash esp_wifi config_manager control_logic telemetry_logger uart_link storage led_status)
