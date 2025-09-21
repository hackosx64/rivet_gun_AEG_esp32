idf_component_register(SRCS "telemetry_logger.c"
                       INCLUDE_DIRS "include"
                       REQUIRES esc_protocol config_manager storage)
