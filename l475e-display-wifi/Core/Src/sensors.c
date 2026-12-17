/*
 * sensors.c
 *
 *  Created on: 7 Nov 2026
 *      Author: Taylor
 */

#include "sensors.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

extern UART_HandleTypeDef huart4;
extern UART_HandleTypeDef hlpuart1;

#define KEY_QUEUE_SIZE   16

static uint8_t rx_byte;
static char line_buf[32];
static uint8_t line_idx = 0;
static volatile int latest_distance_cm = -1;
static volatile uint8_t dist_updated   = 0U;
static volatile int latest_sd_mounted  = -1;
static volatile uint32_t latest_sd_rows = 0U;

static uint8_t hub_rx_byte;
static char hub_line_buf[32];
static uint8_t hub_line_idx = 0;
static volatile int latest_rpm = -1;
static char latest_colour[16] = "---";

static volatile char key_queue[KEY_QUEUE_SIZE];
static volatile uint8_t key_head = 0;
static volatile uint8_t key_tail = 0;

/* Helper: send one short message ("D:25\n") over UART4 to the motor board */
static void send_uart4_line(const char *prefix, int val)
{
	char tx_buf[20];
	int n = snprintf(tx_buf, sizeof(tx_buf), "%s:%d\n", prefix, val);
	if (n > 0) {
		HAL_UART_Transmit(&huart4, (uint8_t *)tx_buf, (uint16_t)n, 20);
	}
}

void sensors_on(void)
{
	line_idx = 0;
	latest_distance_cm = -1;
	dist_updated       = 0U;
	latest_sd_mounted  = -1;
	latest_sd_rows     = 0U;
	key_head = 0;
	key_tail = 0;

	hub_line_idx = 0;
	latest_rpm = -1;
	strcpy(latest_colour, "---");

	HAL_NVIC_SetPriority(LPUART1_IRQn, 2, 0);
	HAL_NVIC_SetPriority(UART4_IRQn, 2, 0);

	HAL_UART_Receive_IT(&hlpuart1, &rx_byte, 1);
	HAL_UART_Receive_IT(&huart4, &hub_rx_byte, 1);
}

int sensors_get_distance_cm(void) { return latest_distance_cm; }

char sensors_pop_key(void)
{
	if (key_head == key_tail) {
		return '\0';
	}
	char k = key_queue[key_tail];
	key_tail = (key_tail + 1) % KEY_QUEUE_SIZE;
	return k;
}

void sensors_off(void)
{
	HAL_UART_AbortReceive_IT(&hlpuart1);
	HAL_UART_AbortReceive_IT(&huart4);
}

int sensors_get_rpm(void)            { return latest_rpm; }
const char* sensors_get_colour(void) { return latest_colour; }
int sensors_get_sd_mounted(void)     { return latest_sd_mounted; }
uint32_t sensors_get_sd_rows(void)   { return latest_sd_rows; }

void sensors_send_state(int state)
{
	send_uart4_line("S", state);
}

/* Send front ultrasonic distance to the motor board */
void sensors_send_distance(int front_cm)
{
	send_uart4_line("D", front_cm);
}

/* Pass any new front ultrasonic reading straight to the motor board */
void sensors_relay_new_distance(void)
{
	__disable_irq();
	uint8_t updated = dist_updated;
	dist_updated = 0U;
	int d_f = latest_distance_cm;
	__enable_irq();

	if (updated) {
		send_uart4_line("D", d_f);
	}
}

void sensors_send_motor(const char *cmd)
{
	char tx_buf[24];
	int n = snprintf(tx_buf, sizeof(tx_buf), "M:%s\n", cmd);
	if (n > 0) {
		HAL_UART_Transmit(&huart4, (uint8_t *)tx_buf, (uint16_t)n, 20);
	}
}

/* UART interrupt: read lines from Ultrasonic/Keypad board (LPUART1) and Motor board (UART4) */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
	if (huart->Instance == LPUART1) {
		char ch = (char)rx_byte;

		if (ch == '\n') {
			line_buf[line_idx] = '\0';
			if (strncmp(line_buf, "D:", 2) == 0) {
				latest_distance_cm = atoi(&line_buf[2]);
				dist_updated = 1U;
			} else if (strncmp(line_buf, "K:", 2) == 0 && line_buf[2] != '\0') {
				uint8_t next_head = (key_head + 1) % KEY_QUEUE_SIZE;
				if (next_head != key_tail) {
					key_queue[key_head] = line_buf[2];
					key_head = next_head;
				}
			}
			line_idx = 0;
		} else if (ch != '\r') {
			if (line_idx < sizeof(line_buf) - 1) {
				line_buf[line_idx++] = ch;
			} else {
				line_idx = 0;
			}
		}

		HAL_UART_Receive_IT(&hlpuart1, &rx_byte, 1);
	} else if (huart->Instance == UART4) {
		char ch = (char)hub_rx_byte;

		if (ch == '\n') {
			hub_line_buf[hub_line_idx] = '\0';
			if (strncmp(hub_line_buf, "R:", 2) == 0) {
				latest_rpm = atoi(&hub_line_buf[2]);
			} else if (strncmp(hub_line_buf, "C:", 2) == 0 && hub_line_buf[2] != '\0') {
				strncpy(latest_colour, &hub_line_buf[2], sizeof(latest_colour) - 1);
				latest_colour[sizeof(latest_colour) - 1] = '\0';
			} else if (strncmp(hub_line_buf, "SD:", 3) == 0) {
				latest_sd_mounted = atoi(&hub_line_buf[3]);
				const char *comma = strchr(&hub_line_buf[3], ',');
				if (comma != NULL) {
					latest_sd_rows = (uint32_t)strtoul(comma + 1, NULL, 10);
				}
			}
			hub_line_idx = 0;
		} else if (ch != '\r') {
			if (hub_line_idx < sizeof(hub_line_buf) - 1) {
				hub_line_buf[hub_line_idx++] = ch;
			} else {
				hub_line_idx = 0;
			}
		}

		HAL_UART_Receive_IT(&huart4, &hub_rx_byte, 1);
	}
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
	if (huart->Instance == LPUART1) {
		line_idx = 0;
		HAL_UART_Receive_IT(&hlpuart1, &rx_byte, 1);
	} else if (huart->Instance == UART4) {
		hub_line_idx = 0;
		HAL_UART_Receive_IT(&huart4, &hub_rx_byte, 1);
	}
}
