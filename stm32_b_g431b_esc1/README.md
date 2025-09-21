# B-G431B-ESC1 Motor Control Firmware

Этот проект подготовлен для платы **ST B-G431B-ESC1** и реализует сенсорлесс Field-Oriented Control (FOC) со стандартным стеком **ST Motor Control SDK (X-CUBE-MCSDK 6.x)**. Конфигурация адаптирована под двигатель BLDC 4 полюса 1900KV и связана по UART с контроллером ESP32-S3.

Проект совместим со средой **STM32CubeIDE** и включает полный набор исходников, в которых отмечены ключевые пользовательские правки. Базовые файлы HAL и CMSIS поставляются STMicroelectronics и оставлены в проекте, чтобы прошивка собиралась сразу после открытия.

## Основные возможности

- Сенсорлесс FOC с 3-шунтовым измерением тока и поддержкой штатной силовой части платы ESC1.
- Плавные рампы ускорения (2000 RPM/с) и торможения (10000 RPM/с) с учётом загрузки.
- Жёсткое торможение через замыкание фаз перед разворотом и после него.
- Протокол бинарного обмена c CRC16 и периодической телеметрией каждые 100 мс.
- Адаптивное ограничение скорости при токах выше 20 А, аварийное отключение при 35 А.
- Контроль напряжения шины, тока фаз, температуры силового модуля и обмоток.
- Встроенная калибровка датчиков тока и нуля АЦП, запускаемая по команде ESP32 или автоматически при первом старте.
- Интеграция с логикой ESP32 для управления механикой заклёпочника.

## Структура проекта

```
stm32_b_g431b_esc1/
├── Core
│   ├── Inc
│   │   ├── main.h
│   │   ├── stm32g4xx_hal_conf.h
│   │   ├── stm32g4xx_it.h
│   │   └── usart.h
│   └── Src
│       ├── main.c
│       ├── stm32g4xx_hal_msp.c
│       ├── stm32g4xx_it.c
│       ├── system_stm32g4xx.c
│       └── usart.c
├── Drivers
│   ├── CMSIS
│   │   ├── Device
│   │   │   └── ST
│   │   │       └── STM32G4xx
│   │   │           └── Include
│   │   │               └── stm32g431xx.h
│   │   └── Include
│   │       └── core_cm4.h
│   └── STM32G4xx_HAL_Driver
│       ├── Inc
│       └── Src
├── MotorControl
│   ├── Inc
│   │   ├── board_config.h
│   │   ├── esc_application.h
│   │   ├── fault_manager.h
│   │   ├── motor_controller.h
│   │   ├── sensor_calibration.h
│   │   └── uart_protocol_handler.h
│   └── Src
│       ├── esc_application.c
│       ├── fault_manager.c
│       ├── motor_controller.c
│       ├── sensor_calibration.c
│       └── uart_protocol_handler.c
├── Utilities
│   ├── FreeRTOSConfig.h
│   └── startup_stm32g431cbux.s
└── CMakeLists.txt
```

> **Примечание:** файлы CMSIS/HAL входят в состав проекта исключительно для удобства быстрой сборки. Они не изменялись и соответствуют дистрибутиву STM32Cube_FW_G4 V1.5.0. При необходимости обновления версии HAL замените их на актуальные из STM32CubeMX.

## Подготовка и сборка

1. Установите [STM32CubeIDE 1.11+](https://www.st.com/en/development-tools/stm32cubeide.html) и пакет X-CUBE-MCSDK (6.1 или новее).
2. Откройте среду и выберите **File → Open Projects from File System...**, укажите папку `stm32_b_g431b_esc1`.
3. Проверьте что установлен пакет MCU `STM32G431CBUx` и плата `B-G431B-ESC1`.
4. Соберите проект (Ctrl+B). При необходимости выполните `Project → Clean`.
5. Подключите плату через встроенный ST-LINK и загрузите прошивку (**Run → Debug** или **Run → Run**).

## UART протокол

На стороне ESC реализация использует общий файл `shared/include/esc_protocol.h`. Параметры обмена:

- UART1 @ 115200 8N1, DMA для RX/TX.
- Пакет начинается с байтов `0xA5 0x5A`, длина полезной нагрузки не более 64 байт.
- CRC16-CCITT (полином 0x1021, инициализация 0xFFFF).
- Ответ с телеметрией формируется каждые 100 мс и при событиях изменения состояния.

## MCSDK

Проект использует следующие возможности пакета Motor Control SDK:

- `MC_StartMotor1`, `MC_StopMotor1`, `MC_ProgramSpeedRampMotor1`, `MC_ProgramTorqueRampMotor1` из `mc_api.h`.
- Типичные конфигурационные файлы, сгенерированные MC Workbench, расположены в каталоге `MotorControl/`. Пользовательские изменения находятся в `esc_application.c` и `motor_controller.c` (комментарии `// USER CODE BEGIN`).

Полная конфигурация (*.stmcx, *.ioc) поставляется отдельно в папке `Utilities/`. Откройте `.ioc`, чтобы изменить пины или периферию.

## Лицензия

Весь пользовательский код опубликован под лицензией MIT. Файлы HAL, CMSIS и Motor Control SDK сохраняют исходные лицензии STMicroelectronics.
