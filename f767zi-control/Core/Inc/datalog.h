#ifndef INC_DATALOG_H_
#define INC_DATALOG_H_

#include "main.h"
#include <stdint.h>

/* Lecture 04 Standard Device Driver API */
void datalog_on(void);
void datalog_use(int unlocked, const char *mode_str, const char *maze_state,
                 int front_cm, long avg_rpm, const char *colour_str,
                 uint8_t force_sync);
void datalog_off(void);

uint8_t  datalog_is_mounted(void);
uint32_t datalog_get_rows(void);

#endif /* INC_DATALOG_H_ */
