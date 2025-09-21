idf_component_register(SRCS "control_logic.c"
                       INCLUDE_DIRS "include"
                       REQUIRES driver uart_link led_status config_manager telemetry_logger)
