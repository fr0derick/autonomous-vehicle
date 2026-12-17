/*
 * sensors.h
 *
 *  Created on: 7 Nov 2026
 *      Author: Taylor
 */

#ifndef INC_SENSORS_H_
#define INC_SENSORS_H_

#include "main.h"

void sensors_on(void);
char sensors_pop_key(void);
void sensors_off(void);

int sensors_get_distance_cm(void);
int sensors_get_rpm(void);
const char * sensors_get_colour(void);
int sensors_get_sd_mounted(void);
uint32_t sensors_get_sd_rows(void);

void sensors_send_state(int state);
void sensors_send_distance(int front_cm);
void sensors_relay_new_distance(void);
void sensors_send_motor(const char *cmd);

#endif /* INC_SENSORS_H_ */
