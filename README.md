# Autonomous Surveying Vehicle - Firmware

Our group's STM32CubeIDE repository for the autonomous surveying vehicle embedded systems project built with three microcontrollers, programmed in C with STM32CubeIDE.

## Structure

| Folder | Microcontroller Board | CubeIDE Project | Responsibilities |
| :--- | :--- | :--- | :--- |
| `f767zi-control/` | `NUCLEO-F767ZI` | `Part2.ioc` | Motor drive, encoders, colour sensing, line/maze navigation, MicroSD datalogging |
| `l475e-display-wifi/` | `B-L475E-IOT01A` | `Vehicle_LCD_IOT.ioc` | `ST7789V` display, onboard Wi-Fi server, `LOCKED`/`UNLOCKED` PIN security system  |
| `l412kb-sensors-keypad/` | `NUCLEO-L412KB` | `Ultrasoundsensor.ioc` | Front ultrasonic sensor and 4x4 keypad input |

### Core Files and functions
- **`f767zi-control/Core/`:** `main`, `motors`, `vehicle_control`, `line_follow`, `tcs3200`, `sd_spi`, `datalog`
- **`l475e-display-wifi/Core/`:** `main`, `display`, `telemetry`, `sensors` *(alongside ST7789 drivers- credit: https://github.com/Floyd-Fish/ST7789-STM32)*
- **`l412kb-sensors-keypad/Core/`:** `main`, `ultrasonic`, `keypad`

Useless IDE metadata and irrelevant compilation outputs are ignored from the repo. Sensitive information like our Wi-Fi SSID and password and keypad PIN were also omitted.

## Inter-MCU Links
- `NUCLEO-L412KB` sends keypad/ultrasonic data to `B-L475E-IOT01A` via UART.
- `B-L475E-IOT01A` exchanges drive/lock commands and telemetry with the `NUCLEO-F767ZI` again using UART.

## Additional Information
1. If you want to replicate this or use it, open `l475e-display-wifi/Core/Inc/telemetry.h` and replace the placeholder `WIFI_SSID` and `WIFI_PASS` strings with your Wi-Fi or hotspot details. 
2. The codebase is built to be highly modular and configurable, so there exists a lot of easily alterable parameters covering aspects across all three boards.
