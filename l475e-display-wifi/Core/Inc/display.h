#ifndef DISPLAY_H
#define DISPLAY_H

#define STATE_LOCKED   0
#define STATE_UNLOCKED 1

/* Warning distance limit (matches motor board obstacle limit) */
#define FRONT_WARN_CM  20

#include "main.h"
#include "st7789.h"

/* Standard Driver API */
void display_on(void);
void display_use(int system_state, int front_cm, int rpm, const char *colour, const char *mode,
                 int sd_mounted, uint32_t sd_rows);
void display_off(void);

/* WIFI & PIN Screen Functions */
void display_wifi_connecting(const char *ssid);
void display_wifi_attempt(int attempt, int max_attempts);
void display_wifi_disconnected(const char *ssid);
void display_wifi_connected(uint8_t ip[4]);
void display_wifi_offline(void);
void display_pin_result(int is_correct);
void display_pin_progress(int digits_entered);

#endif /* DISPLAY_H */
