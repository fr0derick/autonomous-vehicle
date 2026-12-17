#ifndef TELEMETRY_H
#define TELEMETRY_H

#include "main.h"
#include "wifi.h"

/* Security */
#define VEHICLE_PIN "1234"
int keypad_check_pin_stub(void);

/* Wi-Fi Hotspot Credentials (replace placeholders locally before flashing) */
#define WIFI_SSID "YOUR_WIFI_SSID"
#define WIFI_PASS "YOUR_WIFI_PASSWORD"

/* Wi-Fi Offline Fallback Toggle:
 *   1 = Try WIFI_MAX_RETRIES times, then run offline (Keypad + LCD + UART)
 *   0 = Wait indefinitely until Wi-Fi hotspot connects
 */
#define WIFI_OFFLINE_FALLBACK  0
#define WIFI_MAX_RETRIES       2

/* Lecture 04 Standard Driver API */
void telemetry_on(void);
void telemetry_use(void);
void telemetry_off(void);



#endif /* TELEMETRY_H */
