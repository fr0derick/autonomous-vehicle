#ifndef MOTORS_H
#define MOTORS_H

#include "main.h"
#include <stdint.h>

// Encoder and PWM settings (1-wire CH1 rising-edge pulse counting: 1320 / 4 = 330 PPR)
#define ENCODER_CPR       330.0f
#define SAMPLE_TIME_S     0.010f
#define RPM_WINDOW_TICKS  10U
#define RPM_WINDOW_S      0.100f
#define PWM_PERIOD        65535U
#define DRIVE_PWM         36000U

// Motor direction pins (GPIOF)
#define MOTOR_DIR_PORT    GPIOF
#define MOTOR_DIR_A_PINS  (GPIO_PIN_7 | GPIO_PIN_9)
#define MOTOR_DIR_B_PINS  (GPIO_PIN_8 | GPIO_PIN_10)
#define MOTOR_DIR_ALL     (MOTOR_DIR_A_PINS | MOTOR_DIR_B_PINS)

// Functions
void motors_on(void);
void motors_off(void);
void motors_stop(void);
void motors_fwd(uint32_t pwm);
void motors_rev(uint32_t pwm);
void motors_left(uint32_t pwm);
void motors_right(uint32_t pwm);
void motors_get_rpm(float out_rpm[4]);
long motors_get_avg_rpm(void);

#endif
