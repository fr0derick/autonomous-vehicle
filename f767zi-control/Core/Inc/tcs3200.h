#ifndef TCS3200_H
#define TCS3200_H

#include "main.h"
#include <stdint.h>

#define TCS_HW_ENABLED       1

// Sensor pins
#define TCS_S0_PORT          GPIOE
#define TCS_S0_PIN           GPIO_PIN_13
#define TCS_S1_PORT          GPIOF
#define TCS_S1_PIN           GPIO_PIN_14
#define TCS_S2_PORT          GPIOE
#define TCS_S2_PIN           GPIO_PIN_11
#define TCS_S3_PORT          GPIOE
#define TCS_S3_PIN           GPIO_PIN_7

#define TCS_OUT_PORT         GPIOE
#define TCS_OUT_PIN          GPIO_PIN_5
#define TCS_OUT_AF           GPIO_AF3_TIM9
#define TCS_TIM_INSTANCE     TIM9
#define TCS_TIM_CHANNEL      TIM_CHANNEL_1
#define TCS_TIM_ACTIVE_CH    HAL_TIM_ACTIVE_CHANNEL_1
#define TCS_TIM_CLK_ENABLE() __HAL_RCC_TIM9_CLK_ENABLE()
#define TCS_TIM_IRQN         TIM1_BRK_TIM9_IRQn
#define TCS_TIM_IRQ_HANDLER  TIM1_BRK_TIM9_IRQHandler

// Colour calibration values
#define TCS_FILTER_MS        6U
#define TCS_RED_MIN_PW       45U
#define TCS_RED_MAX_PW       430U
#define TCS_GREEN_MIN_PW     40U
#define TCS_GREEN_MAX_PW     420U
#define TCS_BLUE_MIN_PW      35U
#define TCS_BLUE_MAX_PW      350U

#define TCS_BLACK_MAX          85U
#define TCS_WHITE_MIN          120U
#define TCS_WHITE_MAX_SPREAD   35U
#define TCS_YELLOW_MIN_RG      100U
#define TCS_DOM_MARGIN         25U
#define TCS_RED_MIN_VAL        105U
#define TCS_RED_DOM_MARGIN     45U
#define TCS_CONFIRM_COUNT      2U  // Fast 36 ms confirm for line & corners
#define TCS_STOP_CONFIRM_COUNT 5U  // 90 ms confirm for RED so shaded YELLOW edges never false-stop

// Functions
void tcs3200_on(void);
void tcs3200_use(void);
void tcs3200_off(void);
const char* tcs3200_get_colour(void);
void tcs3200_get_rgb(uint8_t *r, uint8_t *g, uint8_t *b);

#endif
