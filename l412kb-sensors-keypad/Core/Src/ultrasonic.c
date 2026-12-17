/*
 * ultrasonic.c
 *
 *  Created on: 10 Nov 2026
 *      Author: 892847
 */

#include "ultrasonic.h"
#include <stddef.h>

extern TIM_HandleTypeDef htim2;

typedef struct {
	GPIO_TypeDef *trig_port;
	uint16_t      trig_pin;
	GPIO_TypeDef *echo_port;
	uint16_t      echo_pin;
} Ultrasonic_Sensor_t;

/* --- Pin list --- */
static const Ultrasonic_Sensor_t sensors[US_COUNT] = {
	[US_FRONT] = { US_FRONT_TRIG_PORT, US_FRONT_TRIG_PIN, US_FRONT_ECHO_PORT, US_FRONT_ECHO_PIN }
};

static int             latest_cm[US_COUNT] = { -1 };
static Ultrasonic_Id_t next_sensor         = US_FRONT;
static uint32_t        last_step_tick      = 0U;

/* --- Generic delay function --- */
static void delay_us(uint32_t us)
{
	uint32_t start = __HAL_TIM_GET_COUNTER(&htim2);
	while ((uint32_t)(__HAL_TIM_GET_COUNTER(&htim2) - start) < us) {
	}
}

/* --- Measure distance in cm from 1 sensor --- */
static int read_sensor_cm(const Ultrasonic_Sensor_t *s)
{
	uint32_t t0 = __HAL_TIM_GET_COUNTER(&htim2);
	while (HAL_GPIO_ReadPin(s->echo_port, s->echo_pin) == GPIO_PIN_SET) {
		if ((uint32_t)(__HAL_TIM_GET_COUNTER(&htim2) - t0) >= US_START_TIMEOUT_US) {
			return -1;
		}
	}

	/* Send 10 us pulse to start sound wave */
	HAL_GPIO_WritePin(s->trig_port, s->trig_pin, GPIO_PIN_RESET);
	delay_us(2U);
	HAL_GPIO_WritePin(s->trig_port, s->trig_pin, GPIO_PIN_SET);
	delay_us(10U);
	HAL_GPIO_WritePin(s->trig_port, s->trig_pin, GPIO_PIN_RESET);

	/* Wait for echo to go HIGH (return) */
	t0 = __HAL_TIM_GET_COUNTER(&htim2);
	while (HAL_GPIO_ReadPin(s->echo_port, s->echo_pin) == GPIO_PIN_RESET) {
		if ((uint32_t)(__HAL_TIM_GET_COUNTER(&htim2) - t0) >= US_START_TIMEOUT_US) {
			return -1;
		}
	}

	/* Time how long echo goes high (sound travel there and back) */
	uint32_t pulse_start = __HAL_TIM_GET_COUNTER(&htim2);
	while (HAL_GPIO_ReadPin(s->echo_port, s->echo_pin) == GPIO_PIN_SET) {
		if ((uint32_t)(__HAL_TIM_GET_COUNTER(&htim2) - pulse_start) >= US_ECHO_TIMEOUT_US) {
			return -1;
		}
	}

	/* Calculate distance from time (microseconds) */
	uint32_t pulse_us = (uint32_t)(__HAL_TIM_GET_COUNTER(&htim2) - pulse_start);
	float dist_cm = (float)pulse_us * 0.017f;
	if (dist_cm < 2.0f || dist_cm > 400.0f) {
		return -1;
	}

	return (int)(dist_cm + 0.5f);
}

/* --- Set up pins for all 3 sensors and start Timer 2 --- */
bool ultrasonic_on(void)
{
	GPIO_InitTypeDef gpio = {0};

	__HAL_RCC_GPIOA_CLK_ENABLE();
	__HAL_RCC_GPIOB_CLK_ENABLE();

	for (uint8_t i = 0U; i < (uint8_t)US_COUNT; i++) {
		HAL_GPIO_WritePin(sensors[i].trig_port, sensors[i].trig_pin, GPIO_PIN_RESET);

		/* TRIG pin sends the pulse out */
		gpio.Pin   = sensors[i].trig_pin;
		gpio.Mode  = GPIO_MODE_OUTPUT_PP;
		gpio.Pull  = GPIO_NOPULL;
		gpio.Speed = GPIO_SPEED_FREQ_LOW;
		HAL_GPIO_Init(sensors[i].trig_port, &gpio);

		/* ECHO pin listens for the return pulse */
		gpio.Pin   = sensors[i].echo_pin;
		gpio.Mode  = GPIO_MODE_INPUT;
		gpio.Pull  = GPIO_PULLDOWN;
		HAL_GPIO_Init(sensors[i].echo_port, &gpio);

		latest_cm[i] = -1;
	}

	next_sensor    = US_FRONT;
	last_step_tick = HAL_GetTick();

	return (HAL_TIM_Base_Start(&htim2) == HAL_OK);
}

/* --- Read 1 sensor every 70 ms in sequence */
bool ultrasonic_use(Ultrasonic_Id_t *updated_id)
{
	uint32_t now = HAL_GetTick();
	if ((uint32_t)(now - last_step_tick) < US_STEP_PERIOD_MS) {
		return false;
	}
	last_step_tick = now;

	Ultrasonic_Id_t id = next_sensor;
	latest_cm[id] = read_sensor_cm(&sensors[id]);
	next_sensor = (Ultrasonic_Id_t)(((uint8_t)id + 1U) % (uint8_t)US_COUNT);

	if (updated_id != NULL) {
		*updated_id = id;
	}
	return true;
}

/* --- Stop Timer 2 and turn off all TRIG pins */
void ultrasonic_off(void)
{
	HAL_TIM_Base_Stop(&htim2);
	for (uint8_t i = 0U; i < (uint8_t)US_COUNT; i++) {
		HAL_GPIO_WritePin(sensors[i].trig_port, sensors[i].trig_pin, GPIO_PIN_RESET);
	}
}

/* --- Get the latest saved distance in cm */
int ultrasonic_get_cm(Ultrasonic_Id_t id)
{
	if ((uint8_t)id >= (uint8_t)US_COUNT) {
		return -1;
	}
	return latest_cm[id];
}
