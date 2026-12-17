/*
 * ultrasonic.h
 *
 *  Created on: 10 Nov 2026
 *      Author: 892847
 */

#ifndef INC_ULTRASONIC_H_
#define INC_ULTRASONIC_H_

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum {
	US_FRONT = 	0,
	US_COUNT = 	1
} Ultrasonic_Id_t;


/* --- Front ultrasound sensor pin map (L412KB) --- */
#define US_FRONT_TRIG_PORT 	GPIOA
#define US_FRONT_TRIG_PIN 	GPIO_PIN_3 // A2
#define US_FRONT_ECHO_PORT 	GPIOA
#define US_FRONT_ECHO_PIN  	GPIO_PIN_4 // A3

/* --- Timing Constants --- */
#define US_STEP_PERIOD_MS	60U		// 60 ms echo decay (~16.7 Hz front update rate)
#define US_START_TIMEOUT_US 2500U	// Stop waiting after 2.5 ms if sensor is not plugged in
#define US_ECHO_TIMEOUT_US 	25000U	// Max sound travel time (25 ms = ~425 cm)


/* --- Functions --- */
bool ultrasonic_on(void);
bool ultrasonic_use(Ultrasonic_Id_t *updated_id);
void ultrasonic_off(void);
int  ultrasonic_get_cm(Ultrasonic_Id_t id);


#endif /* INC_ULTRASONIC_H_ */
