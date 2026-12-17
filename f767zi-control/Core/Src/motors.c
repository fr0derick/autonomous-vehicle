#include "motors.h"

extern TIM_HandleTypeDef htim1;
extern TIM_HandleTypeDef htim2;
extern TIM_HandleTypeDef htim3;
extern TIM_HandleTypeDef htim4;
extern TIM_HandleTypeDef htim5;
extern TIM_HandleTypeDef htim6;

static volatile float rpm_motor[4] = {0};
static volatile uint32_t last_count[4] = {0};
static uint32_t hist_ticks[4][RPM_WINDOW_TICKS] = {{0}};
static uint32_t win_sum[4] = {0};
static uint8_t  hist_idx = 0U;

static void set_all_pwm(uint32_t compare)
{
    if (compare > PWM_PERIOD) compare = PWM_PERIOD;
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, compare);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, compare);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_3, compare);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_4, compare);
}

void motors_on(void)
{
    for (uint8_t i = 0U; i < 4U; ++i) {
        rpm_motor[i] = 0.0f;
        win_sum[i] = 0U;
        for (uint8_t j = 0U; j < RPM_WINDOW_TICKS; ++j) {
            hist_ticks[i][j] = 0U;
        }
    }
    hist_idx = 0U;

    if (HAL_TIM_Base_Start(&htim1) != HAL_OK ||
        HAL_TIM_Base_Start(&htim2) != HAL_OK ||
        HAL_TIM_Base_Start(&htim4) != HAL_OK ||
        HAL_TIM_Base_Start(&htim5) != HAL_OK) Error_Handler();

    if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1) != HAL_OK ||
        HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2) != HAL_OK ||
        HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_3) != HAL_OK ||
        HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_4) != HAL_OK) Error_Handler();

    last_count[0] = __HAL_TIM_GET_COUNTER(&htim1);
    last_count[1] = __HAL_TIM_GET_COUNTER(&htim2);
    last_count[2] = __HAL_TIM_GET_COUNTER(&htim4);
    last_count[3] = __HAL_TIM_GET_COUNTER(&htim5);
    set_all_pwm(0);

    if (HAL_TIM_Base_Start_IT(&htim6) != HAL_OK) Error_Handler();
}

void motors_off(void)
{
    set_all_pwm(0);
}

void motors_stop(void)
{
    set_all_pwm(0);
}

void motors_fwd(uint32_t pwm)
{
    HAL_GPIO_WritePin(MOTOR_DIR_PORT, MOTOR_DIR_A_PINS, GPIO_PIN_SET);
    HAL_GPIO_WritePin(MOTOR_DIR_PORT, MOTOR_DIR_B_PINS, GPIO_PIN_RESET);
    set_all_pwm(pwm);
}

void motors_rev(uint32_t pwm)
{
    HAL_GPIO_WritePin(MOTOR_DIR_PORT, MOTOR_DIR_A_PINS, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(MOTOR_DIR_PORT, MOTOR_DIR_B_PINS, GPIO_PIN_SET);
    set_all_pwm(pwm);
}

void motors_left(uint32_t pwm)
{
    HAL_GPIO_WritePin(MOTOR_DIR_PORT, MOTOR_DIR_ALL, GPIO_PIN_SET);
    set_all_pwm(pwm);
}

void motors_right(uint32_t pwm)
{
    HAL_GPIO_WritePin(MOTOR_DIR_PORT, MOTOR_DIR_ALL, GPIO_PIN_RESET);
    set_all_pwm(pwm);
}

void motors_get_rpm(float out_rpm[4])
{
    for (uint8_t i = 0U; i < 4U; ++i) {
        out_rpm[i] = rpm_motor[i];
    }
}

long motors_get_avg_rpm(void)
{
    float sum = 0.0f;
    uint8_t active = 0U;
    for (uint8_t i = 0U; i < 4U; ++i) {
        float r = rpm_motor[i];
        if (r < 0.0f) r = -r;
        if (r > 1.0f) {
            sum += r;
            active++;
        }
    }
    if (active == 0U) return 0L;
    return (long)((sum / (float)active) + 0.5f);
}

// Runs every 10 ms (TIM6) to update wheel RPM over a 100 ms rolling window
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance != TIM6) return;

    uint32_t now[4] = {
        __HAL_TIM_GET_COUNTER(&htim1),
        __HAL_TIM_GET_COUNTER(&htim2),
        __HAL_TIM_GET_COUNTER(&htim4),
        __HAL_TIM_GET_COUNTER(&htim5)
    };
    uint32_t d[4] = {
        (uint16_t)(now[0] - last_count[0]),
        (uint32_t)(now[1] - last_count[1]),
        (uint16_t)(now[2] - last_count[2]),
        (uint32_t)(now[3] - last_count[3])
    };

    for (uint8_t i = 0U; i < 4U; ++i) {
        last_count[i] = now[i];
        win_sum[i] -= hist_ticks[i][hist_idx];
        hist_ticks[i][hist_idx] = d[i];
        win_sum[i] += d[i];
        rpm_motor[i] = ((float)win_sum[i] * 60.0f) / (ENCODER_CPR * RPM_WINDOW_S);
    }
    hist_idx = (uint8_t)((hist_idx + 1U) % RPM_WINDOW_TICKS);
}
