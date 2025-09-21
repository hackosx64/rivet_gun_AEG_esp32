cmake_minimum_required(VERSION 3.16)
set(EXTRA_COMPONENT_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/components/led_status
    ${CMAKE_CURRENT_LIST_DIR}/components/storage
    ${CMAKE_CURRENT_LIST_DIR}/components/web
    ${CMAKE_CURRENT_LIST_DIR}/components/uart_link
    ${CMAKE_CURRENT_LIST_DIR}/components/control_logic
    ${CMAKE_CURRENT_LIST_DIR}/components/config_manager
    ${CMAKE_CURRENT_LIST_DIR}/components/telemetry_logger
    ${CMAKE_CURRENT_LIST_DIR}/../shared
)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(rivet_gun_controller)
spiffs_create_partition_image(storage ${CMAKE_CURRENT_LIST_DIR}/spiffs_image FLASH_IN_PROJECT)
