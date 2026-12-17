#include "tcs3200.h"
#include <string.h>

static uint8_t rgb_r = 0U, rgb_g = 0U, rgb_b = 0U;
static const char *current_colour = "WHITE";

#if TCS_HW_ENABLED
static TIM_HandleTypeDef htim_tcs;
static volatile uint16_t start_cnt = 0U;
static volatile uint16_t latest_pw = 0U;
static volatile uint8_t edge_step = 0U;
static volatile uint8_t pulse_valid = 0U;
static uint8_t filter_step = 0U;
static uint32_t last_filter_tick = 0U;
static const char *pending_colour = "WHITE";
static uint8_t confirm_count = 0U;

static void init_gpio_out(GPIO_TypeDef *port, uint16_t pin)
{
    GPIO_InitTypeDef g = {0};
    HAL_GPIO_WritePin(port, pin, GPIO_PIN_RESET);
    g.Pin = pin;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(port, &g);
}

static void select_filter(uint8_t step)
{
    if (step == 0U) {        // Red
        HAL_GPIO_WritePin(TCS_S2_PORT, TCS_S2_PIN, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(TCS_S3_PORT, TCS_S3_PIN, GPIO_PIN_RESET);
    } else if (step == 1U) { // Green
        HAL_GPIO_WritePin(TCS_S2_PORT, TCS_S2_PIN, GPIO_PIN_SET);
        HAL_GPIO_WritePin(TCS_S3_PORT, TCS_S3_PIN, GPIO_PIN_SET);
    } else {                 // Blue
        HAL_GPIO_WritePin(TCS_S2_PORT, TCS_S2_PIN, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(TCS_S3_PORT, TCS_S3_PIN, GPIO_PIN_SET);
    }
}

static uint8_t pulse_to_u8(uint16_t pw, uint8_t valid, uint16_t min_pw, uint16_t max_pw)
{
    if (!valid || pw >= max_pw) return 0U;   // Dark = 0
    if (pw <= min_pw)           return 255U; // Bright = 255
    return (uint8_t)(((uint32_t)(max_pw - pw) * 255U) / (uint32_t)(max_pw - min_pw));
}

static const char* classify_rgb(uint8_t R, uint8_t G, uint8_t B)
{
    uint8_t max_c = R;
    if (G > max_c) max_c = G;
    if (B > max_c) max_c = B;

    uint8_t min_c = R;
    if (G < min_c) min_c = G;
    if (B < min_c) min_c = B;

    if (R < TCS_BLACK_MAX && G < TCS_BLACK_MAX && B < TCS_BLACK_MAX) {
        return "BLACK";
    }
    // Check colours before white
    if (R > TCS_YELLOW_MIN_RG && G > TCS_YELLOW_MIN_RG &&
        (uint16_t)R > (uint16_t)B + 30U && (uint16_t)G > (uint16_t)B + 30U) {
        return "YELLOW";
    }
    if (R >= TCS_RED_MIN_VAL &&
        (uint16_t)R > (uint16_t)G + TCS_RED_DOM_MARGIN &&
        (uint16_t)R > (uint16_t)B + TCS_RED_DOM_MARGIN) {
        return "RED";
    }
    if ((uint16_t)G > (uint16_t)R + TCS_DOM_MARGIN && (uint16_t)G > (uint16_t)B + TCS_DOM_MARGIN) {
        return "GREEN";
    }
    if ((uint16_t)B > (uint16_t)R + TCS_DOM_MARGIN && (uint16_t)B > (uint16_t)G + TCS_DOM_MARGIN) {
        return "BLUE";
    }
    if (R >= TCS_WHITE_MIN && G >= TCS_WHITE_MIN && B >= TCS_WHITE_MIN &&
        (uint8_t)(max_c - min_c) <= TCS_WHITE_MAX_SPREAD) {
        return "WHITE";
    }
    return "BLACK";
}

static void arm_single_capture(void)
{
    edge_step = 0U;
    pulse_valid = 0U;
    HAL_TIM_IC_Start_IT(&htim_tcs, TCS_TIM_CHANNEL);
}

void TCS_TIM_IRQ_HANDLER(void)
{
    HAL_TIM_IRQHandler(&htim_tcs);
}

void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TCS_TIM_INSTANCE && htim->Channel == TCS_TIM_ACTIVE_CH) {
        uint16_t cnt = (uint16_t)HAL_TIM_ReadCapturedValue(htim, TCS_TIM_CHANNEL);
        if (edge_step == 0U) {
            edge_step = 1U;
        } else if (edge_step == 1U) {
            start_cnt = cnt;
            edge_step = 2U;
        } else {
            latest_pw = (uint16_t)(cnt - start_cnt);
            pulse_valid = 1U;
            HAL_TIM_IC_Stop_IT(&htim_tcs, TCS_TIM_CHANNEL);
        }
    }
}
#endif

void tcs3200_on(void)
{
#if TCS_HW_ENABLED
    GPIO_InitTypeDef g = {0};
    TIM_IC_InitTypeDef ic = {0};

    init_gpio_out(TCS_S0_PORT, TCS_S0_PIN);
    init_gpio_out(TCS_S1_PORT, TCS_S1_PIN);
    init_gpio_out(TCS_S2_PORT, TCS_S2_PIN);
    init_gpio_out(TCS_S3_PORT, TCS_S3_PIN);

    // Set sensor output speed to 20%
    HAL_GPIO_WritePin(TCS_S0_PORT, TCS_S0_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(TCS_S1_PORT, TCS_S1_PIN, GPIO_PIN_RESET);

    g.Pin = TCS_OUT_PIN;
    g.Mode = GPIO_MODE_AF_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    g.Alternate = TCS_OUT_AF;
    HAL_GPIO_Init(TCS_OUT_PORT, &g);

    TCS_TIM_CLK_ENABLE();
    htim_tcs.Instance = TCS_TIM_INSTANCE;
    htim_tcs.Init.Prescaler = 48U - 1U;
    htim_tcs.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim_tcs.Init.Period = 65535U;
    htim_tcs.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim_tcs.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    HAL_TIM_IC_Init(&htim_tcs);

    ic.ICPolarity = TIM_INPUTCHANNELPOLARITY_BOTHEDGE;
    ic.ICSelection = TIM_ICSELECTION_DIRECTTI;
    ic.ICPrescaler = TIM_ICPSC_DIV1;
    ic.ICFilter = 0U;
    HAL_TIM_IC_ConfigChannel(&htim_tcs, &ic, TCS_TIM_CHANNEL);

    HAL_NVIC_SetPriority(TCS_TIM_IRQN, 2U, 0U);
    HAL_NVIC_EnableIRQ(TCS_TIM_IRQN);

    filter_step = 0U;
    pending_colour = current_colour;
    confirm_count = 0U;
    select_filter(0U);
    last_filter_tick = HAL_GetTick();
    arm_single_capture();
#endif
}

void tcs3200_use(void)
{
#if TCS_HW_ENABLED
    uint32_t now = HAL_GetTick();
    if ((uint32_t)(now - last_filter_tick) < TCS_FILTER_MS) return;
    last_filter_tick = now;

    HAL_TIM_IC_Stop_IT(&htim_tcs, TCS_TIM_CHANNEL);

    if (filter_step == 0U) {
        rgb_r = pulse_to_u8(latest_pw, pulse_valid, TCS_RED_MIN_PW, TCS_RED_MAX_PW);
        filter_step = 1U;
    } else if (filter_step == 1U) {
        rgb_g = pulse_to_u8(latest_pw, pulse_valid, TCS_GREEN_MIN_PW, TCS_GREEN_MAX_PW);
        filter_step = 2U;
    } else {
        rgb_b = pulse_to_u8(latest_pw, pulse_valid, TCS_BLUE_MIN_PW, TCS_BLUE_MAX_PW);
        const char *raw = classify_rgb(rgb_r, rgb_g, rgb_b);
        uint8_t needed = (strcmp(raw, "RED") == 0) ? TCS_STOP_CONFIRM_COUNT : TCS_CONFIRM_COUNT;
        if (strcmp(raw, pending_colour) == 0) {
            if (confirm_count < needed) {
                confirm_count++;
            }
        } else {
            pending_colour = raw;
            confirm_count = 1U;
        }
        // Require extra confirmation scans before latching RED stop
        if (confirm_count >= needed) {
            current_colour = pending_colour;
        }
        filter_step = 0U;
    }

    select_filter(filter_step);
    arm_single_capture();
#endif
}

void tcs3200_off(void)
{
#if TCS_HW_ENABLED
    HAL_TIM_IC_Stop_IT(&htim_tcs, TCS_TIM_CHANNEL);
    HAL_GPIO_WritePin(TCS_S0_PORT, TCS_S0_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(TCS_S1_PORT, TCS_S1_PIN, GPIO_PIN_RESET);
#endif
}

const char* tcs3200_get_colour(void) { return current_colour; }

void tcs3200_get_rgb(uint8_t *r, uint8_t *g, uint8_t *b)
{
    if (r) *r = rgb_r;
    if (g) *g = rgb_g;
    if (b) *b = rgb_b;
}
