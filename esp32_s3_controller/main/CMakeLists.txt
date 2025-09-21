idf_component_register(SRCS "app_main.c"
                       INCLUDE_DIRS "."
                       REQUIRES led_status storage web uart_link control_logic config_manager telemetry_logger)
