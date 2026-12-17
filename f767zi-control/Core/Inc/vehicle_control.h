#ifndef VEHICLE_CONTROL_H
#define VEHICLE_CONTROL_H

#include "main.h"
#include <stdint.h>

// 1 = start/stop with blue board button, 0 = normal Wi-Fi PIN mode
#define STANDALONE_LINE_TEST  0
#define START_DELAY_MS        1500U
#define BTN_DEBOUNCE_MS       250U

#define OBSTACLE_CM           20
#define SERIAL_PERIOD_MS      200U

// Drive commands
#define CMD_STOP              0U
#define CMD_FWD               1U
#define CMD_REV               2U
#define CMD_LEFT              3U
#define CMD_RIGHT             4U
#define CMD_AUTO              5U
#define CMD_LINE              6U

// Functions
void vehicle_control_on(void);
void vehicle_control_use(void);

#endif
