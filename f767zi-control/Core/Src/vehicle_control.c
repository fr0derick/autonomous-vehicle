#include "vehicle_control.h"
#include "motors.h"
#include "tcs3200.h"
#include "line_follow.h"
#include "datalog.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>

extern UART_HandleTypeDef huart3;
extern UART_HandleTypeDef huart6;



/* --- State Variables --- */
static uint8_t iot_rx_byte;
static char iot_line_buf[32];
static uint8_t iot_line_idx = 0U;

static volatile int vehicle_unlocked = 0;
static volatile int obstacle_cm = -1;
static volatile uint8_t drive_cmd = CMD_STOP;

static volatile uint8_t stub_colour_idx = 0U;
static uint32_t last_report_tick = 0U;

#if STANDALONE_LINE_TEST
static uint8_t standalone_arming = 0U;
static uint32_t standalone_arm_tick = 0U;
static uint8_t prev_btn_state = 0U;
static uint32_t last_btn_tick = 0U;
#endif



/* --- SENSOR READING HELPER FUNCTIONS --- */
static const char* drive_cmd_name(uint8_t cmd)
{
    switch (cmd) {
    case CMD_FWD:   return "FWD";
    case CMD_REV:   return "REV";
    case CMD_LEFT:  return "LEFT";
    case CMD_RIGHT: return "RIGHT";
    case CMD_AUTO:  return "AUTO";
    case CMD_LINE:  return "LINE";
    default:        return "STOP";
    }
}

static const char* read_colour(void)
{
#if TCS_HW_ENABLED
    return tcs3200_get_colour();
#else
    static const char * const colours[6] = {
        COLOUR_LINE, COLOUR_BG, COLOUR_YELLOW, COLOUR_BLUE, COLOUR_GREEN, COLOUR_STOP
    };
    uint8_t idx = stub_colour_idx;
    if (idx >= 6U) idx = 0U;
    return colours[idx];
#endif
}



/* --- START/STOP (In standalone test mdoe) --- */
#if STANDALONE_LINE_TEST
static void poll_standalone_button(void)
{
    uint32_t now = HAL_GetTick();
    uint8_t pressed = (HAL_GPIO_ReadPin(USER_Btn_GPIO_Port, USER_Btn_Pin) == GPIO_PIN_SET) ? 1U : 0U;

    if (pressed && !prev_btn_state && (uint32_t)(now - last_btn_tick) >= BTN_DEBOUNCE_MS) {
        last_btn_tick = now;
        uint8_t st = line_follow_get_state();
        bool active_run = (vehicle_unlocked && drive_cmd == CMD_LINE &&
                           st != LINE_STOPPED && st != LINE_LOST);
        if (standalone_arming || active_run) {
            standalone_arming = 0U;
            vehicle_unlocked = 0;
            drive_cmd = CMD_STOP;
            line_follow_reset();
        } else {
            vehicle_unlocked = 0;
            drive_cmd = CMD_STOP;
            line_follow_reset();
            standalone_arming = 1U;
            standalone_arm_tick = now;
        }
    }
    prev_btn_state = pressed;

    if (standalone_arming && (uint32_t)(now - standalone_arm_tick) >= START_DELAY_MS) {
        standalone_arming = 0U;
        line_follow_reset();
        vehicle_unlocked = 1;
        drive_cmd = CMD_LINE;
    }
}
#endif



/* --- DRIVE MODE SWITCH AND BOARD LEDS --- */
static void apply_drive(void)
{
    const char *col = read_colour();
    uint8_t st = line_follow_get_state();
    bool warn_led = (strcmp(col, COLOUR_BG) == 0 ||
                     strcmp(col, COLOUR_STOP) == 0 ||
                     st == LINE_LOST ||
                     st == LINE_STOPPED);

    // Blink blue LED while waiting 1.5s to start
    GPIO_PinState blue_state = vehicle_unlocked ? GPIO_PIN_SET : GPIO_PIN_RESET;
#if STANDALONE_LINE_TEST
    if (standalone_arming) {
        blue_state = ((((uint32_t)(HAL_GetTick() - standalone_arm_tick)) / 200U) % 2U == 0U)
                     ? GPIO_PIN_SET : GPIO_PIN_RESET;
    }
#endif
    HAL_GPIO_WritePin(GPIOB, LD2_Pin, blue_state);
    HAL_GPIO_WritePin(GPIOB, LD3_Pin, warn_led ? GPIO_PIN_SET : GPIO_PIN_RESET);

    uint8_t cmd = drive_cmd;
    if (cmd != CMD_LINE) {
        line_follow_reset();
    }

    if (!vehicle_unlocked || cmd == CMD_STOP) {
        motors_stop();
        return;
    }

    int dist = obstacle_cm;
    bool blocked = (dist > 0 && dist < OBSTACLE_CM);

    switch (cmd) {
    case CMD_FWD:
        if (blocked) motors_stop();
        else         motors_fwd(DRIVE_PWM);
        break;

    case CMD_REV:
        motors_rev(DRIVE_PWM);
        break;

    case CMD_LEFT:
        motors_left(DRIVE_PWM);
        break;

    case CMD_RIGHT:
        motors_right(DRIVE_PWM);
        break;

    case CMD_AUTO:
        if (blocked) motors_right(DRIVE_PWM);
        else         motors_fwd(DRIVE_PWM);
        break;

    case CMD_LINE:
        line_follow_use(col, blocked);
        break;

    default:
        motors_stop();
        break;
    }
}



/* --- SEND SPEED/COLOUR DATA (WIFI BOARD AND USB) --- */
static void send_iot_telemetry(void)
{
    char tx[32];
    int n = snprintf(tx, sizeof(tx), "R:%ld\n", motors_get_avg_rpm());
    if (n > 0) {
        HAL_UART_Transmit(&huart6, (uint8_t *)tx, (uint16_t)n, 20);
    }

    n = snprintf(tx, sizeof(tx), "C:%s\n", read_colour());
    if (n > 0) {
        HAL_UART_Transmit(&huart6, (uint8_t *)tx, (uint16_t)n, 20);
    }
}

static void print_rpm(void)
{
    char buf[192];
    uint8_t cr = 0U, cg = 0U, cb = 0U;
    float r[4] = {0};
    tcs3200_get_rgb(&cr, &cg, &cb);
    motors_get_rpm(r);

    int n = snprintf(buf, sizeof(buf),
        "S:%d Cmd:%s LnSt:%s Col:%s(%u,%u,%u) D:%d SD:%u(%lu) | M1:%ld M2:%ld M3:%ld M4:%ld RPM\r\n",
        vehicle_unlocked, drive_cmd_name(drive_cmd), line_follow_state_name(),
        read_colour(), (unsigned)cr, (unsigned)cg, (unsigned)cb,
        obstacle_cm,
        (unsigned)datalog_is_mounted(), (unsigned long)datalog_get_rows(),
        (long)r[0], (long)r[1], (long)r[2], (long)r[3]);
    if (n > 0 && n < (int)sizeof(buf)) {
        HAL_UART_Transmit(&huart3, (uint8_t *)buf, (uint16_t)n, 100);
    }
}



/* --- MAIN SETUP AND FUNCTIONS --- */
//These are called from main.c

void vehicle_control_on(void)
{
    last_report_tick = HAL_GetTick();
    HAL_UART_Receive_IT(&huart6, &iot_rx_byte, 1);
}

void vehicle_control_use(void)
{
#if STANDALONE_LINE_TEST
    poll_standalone_button();
#endif
    apply_drive();

    uint8_t st = line_follow_get_state();
    uint8_t force_sync = (drive_cmd == CMD_STOP || st == LINE_STOPPED || st == LINE_LOST) ? 1U : 0U;
    datalog_use(vehicle_unlocked, drive_cmd_name(drive_cmd), line_follow_state_name(),
                obstacle_cm, motors_get_avg_rpm(), read_colour(), force_sync);

    uint32_t now = HAL_GetTick();
    if ((uint32_t)(now - last_report_tick) >= SERIAL_PERIOD_MS) {
        last_report_tick = now;
        send_iot_telemetry();
        print_rpm();
    }
}



/* --- RECEIVE COMMANDS FROM WIFI BOARD --- */
//USART6 interrupt

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART6) {
        char ch = (char)iot_rx_byte;

        if (ch == '\n') {
            iot_line_buf[iot_line_idx] = '\0';

            if (strncmp(iot_line_buf, "S:", 2) == 0) {
                vehicle_unlocked = atoi(&iot_line_buf[2]);
                if (!vehicle_unlocked) {
                    drive_cmd = CMD_STOP;
                }
            } else if (strncmp(iot_line_buf, "D:", 2) == 0) {
                obstacle_cm = atoi(&iot_line_buf[2]);
            } else if (strncmp(iot_line_buf, "M:", 2) == 0) {
                const char *m = &iot_line_buf[2];
                if (strcmp(m, "CLR") == 0) {
                    stub_colour_idx = (uint8_t)((stub_colour_idx + 1U) % 6U);
                } else if (strcmp(m, "FWD") == 0)   drive_cmd = CMD_FWD;
                else if (strcmp(m, "REV") == 0)     drive_cmd = CMD_REV;
                else if (strcmp(m, "LEFT") == 0)    drive_cmd = CMD_LEFT;
                else if (strcmp(m, "RIGHT") == 0)   drive_cmd = CMD_RIGHT;
                else if (strcmp(m, "AUTO") == 0)    drive_cmd = CMD_AUTO;
                else if (strcmp(m, "LINE") == 0) {
                    line_follow_reset();
                    drive_cmd = CMD_LINE;
                }
                else                                drive_cmd = CMD_STOP;
            }
            iot_line_idx = 0U;
        } else if (ch != '\r') {
            if (iot_line_idx < sizeof(iot_line_buf) - 1U) {
                iot_line_buf[iot_line_idx++] = ch;
            } else {
                iot_line_idx = 0U;
            }
        }

        HAL_UART_Receive_IT(&huart6, &iot_rx_byte, 1);
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART6) {
        iot_line_idx = 0U;
        HAL_UART_Receive_IT(&huart6, &iot_rx_byte, 1);
    }
}
