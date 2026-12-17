#include "telemetry.h"
#include "display.h"
#include <string.h>
#include <stdio.h>
#include "sensors.h"

static uint8_t IP_Addr[4];
static uint8_t rx_text[500];
static uint16_t rx_len = 0;
static char html_body[1100];
static uint8_t tx_text[1200];
static uint16_t tx_len = 0;
static int system_state = STATE_LOCKED;
static int distance_cm = -1;
static int wheel_rpm   = -1;
static const char *colour_str = "---";
static const char *drive_mode = "STOP";
static char pin_buf[5];
static int pin_len = 0;
static uint32_t last_lcd_tick = 0;
static uint32_t last_wifi_tick = 0;
static int sd_mounted = -1;
static uint32_t sd_rows = 0U;
static int wifi_online = 0;
static uint8_t wifi_fail_count = 0;

int keypad_check_pin_stub(void) {
	return 0;
}

static void format_status_line(char *buf, size_t len)
{
	char f_str[12], rpm_str[16], sd_str[28];
	if (distance_cm < 0) snprintf(f_str, sizeof(f_str), "---");
	else                 snprintf(f_str, sizeof(f_str), "%d", distance_cm);
	if (wheel_rpm < 0)   snprintf(rpm_str, sizeof(rpm_str), "--- RPM");
	else                 snprintf(rpm_str, sizeof(rpm_str), "%d RPM", wheel_rpm);

	if (sd_mounted == 1)      snprintf(sd_str, sizeof(sd_str), "LOGGING (%lu rows)", (unsigned long)sd_rows);
	else if (sd_mounted == 0) snprintf(sd_str, sizeof(sd_str), "NO CARD");
	else                      snprintf(sd_str, sizeof(sd_str), "---");

	snprintf(buf, len,
			"Mode: <b>%s</b> | Speed: <b>%s</b><br>"
			"Front: <b>%s cm</b> | Colour: <b>%s</b><br>"
			"SD Card: <b>%s</b>",
			drive_mode, rpm_str, f_str, colour_str, sd_str);
}

static void send_http_response(const char *content_type, const char *body)
{
	int body_len = (int)strlen(body);
	int total_len = snprintf((char *)tx_text, sizeof(tx_text),
			"HTTP/1.1 200 OK\r\n"
			"Content-Type: %s\r\n"
			"Content-Length: %d\r\n"
			"Cache-Control: no-store\r\n"
			"Connection: close\r\n\r\n%s",
			content_type, body_len, body);
	if (total_len > 0 && total_len < (int)sizeof(tx_text)) {
		WIFI_SendData(0, tx_text, (uint16_t)total_len, &tx_len, 500);
	}
}

/* Join Wi-Fi hotspot and start HTTP server (returns 1 if online, 0 if offline) */
static int start_wifi_server(void)
{
	/* Let 3.3 V rail settle on cold battery power-up before pulsing Wi-Fi RST */
	HAL_Delay(400);

#if WIFI_OFFLINE_FALLBACK
	int init_ok = 0;
	for (int i = 0; i < 3; i++) {
		if (WIFI_Init() == WIFI_STATUS_OK) {
			init_ok = 1;
			break;
		}
		HAL_Delay(300);
	}
	if (!init_ok) {
		return 0;
	}

	int connected = 0;
	for (int attempt = 1; attempt <= WIFI_MAX_RETRIES; attempt++) {
		display_wifi_attempt(attempt, WIFI_MAX_RETRIES);
		if (WIFI_Connect(WIFI_SSID, WIFI_PASS, WIFI_ECN_WPA2_PSK) == WIFI_STATUS_OK) {
			connected = 1;
			break;
		}
		if (attempt < WIFI_MAX_RETRIES) {
			WIFI_Init();
			HAL_Delay(500);
		}
	}
	if (!connected) {
		return 0;
	}
#else
	while (1) {
		if (WIFI_Init() == WIFI_STATUS_OK &&
		    WIFI_Connect(WIFI_SSID, WIFI_PASS, WIFI_ECN_WPA2_PSK) == WIFI_STATUS_OK) {
			break;
		}
		HAL_Delay(500);
	}
#endif

	WIFI_GetIP_Address(IP_Addr, 4);
	WIFI_StartServer(0, WIFI_TCP_PROTOCOL, 3, "http", 80);
	return 1;
}

void telemetry_on(void)
{
	sensors_send_state(STATE_LOCKED);
	sensors_send_motor("STOP");
	display_wifi_connecting(WIFI_SSID);

	wifi_online = start_wifi_server();
	if (wifi_online) {
		display_wifi_connected(IP_Addr);
	} else {
		display_wifi_offline();
	}

	last_lcd_tick = HAL_GetTick();
	last_wifi_tick = last_lcd_tick;
	sd_mounted = sensors_get_sd_mounted();
	sd_rows    = sensors_get_sd_rows();
	display_use(system_state, distance_cm, wheel_rpm, colour_str, drive_mode, sd_mounted, sd_rows);
}

void telemetry_use(void)
{
	/* 1. Read any keypad button presses received over LPUART1 */
	char k;
	while ((k = sensors_pop_key()) != '\0') {
		if (system_state == STATE_LOCKED) {
			if (k == '*') {
				pin_len = 0;
				display_pin_progress(0);
			} else if (k != '#') {
				pin_buf[pin_len++] = k;
				display_pin_progress(pin_len);

				if (pin_len == 4) {
					pin_buf[4] = '\0';
					pin_len = 0;
					HAL_Delay(150);

					if (strcmp(pin_buf, VEHICLE_PIN) == 0) {
						system_state = STATE_UNLOCKED;
						drive_mode = "STOP";
						distance_cm = sensors_get_distance_cm();
						wheel_rpm   = sensors_get_rpm();
						colour_str  = sensors_get_colour();
						sd_mounted  = sensors_get_sd_mounted();
						sd_rows     = sensors_get_sd_rows();
						sensors_send_state(STATE_UNLOCKED);
						sensors_send_motor("STOP");
						sensors_send_distance(distance_cm);
						display_pin_result(1);
						display_use(system_state, distance_cm, wheel_rpm, colour_str, drive_mode, sd_mounted, sd_rows);
					} else {
						display_pin_result(0);
						display_use(system_state, distance_cm, wheel_rpm, colour_str, drive_mode, sd_mounted, sd_rows);
					}
				}
			}
		} else if (system_state == STATE_UNLOCKED) {
			if (k == '*') {
				system_state = STATE_LOCKED;
				drive_mode = "STOP";
				pin_len = 0;
				sensors_send_motor("STOP");
				sensors_send_state(STATE_LOCKED);
				HAL_GPIO_WritePin(LED2_GPIO_Port, LED2_Pin, GPIO_PIN_RESET);
				display_use(system_state, distance_cm, wheel_rpm, colour_str, drive_mode, sd_mounted, sd_rows);
			}
		}
	}

	/* 2. Pass any new front ultrasonic reading straight to the motor board when UNLOCKED */
	if (system_state == STATE_UNLOCKED) {
		sensors_relay_new_distance();
	}

	/* 3. Sync state every 500 ms, and refresh live LCD telemetry when UNLOCKED */
	if (HAL_GetTick() - last_lcd_tick >= 500) {
		last_lcd_tick = HAL_GetTick();
		sensors_send_state(system_state);
		sd_mounted = sensors_get_sd_mounted();
		sd_rows    = sensors_get_sd_rows();

		if (system_state == STATE_UNLOCKED) {
			distance_cm = sensors_get_distance_cm();
			wheel_rpm   = sensors_get_rpm();
			colour_str  = sensors_get_colour();
			sensors_send_distance(distance_cm);
			display_use(system_state, distance_cm, wheel_rpm, colour_str, drive_mode, sd_mounted, sd_rows);
		}
	}

	/* 4. Single-pass HTTP web server check — skipped when offline */
	if (!wifi_online) {
		return;
	}

	WIFI_Status_t server_status = WIFI_WaitServerConnection(0, 10, NULL, 0, NULL);
	if (server_status == WIFI_STATUS_OK) {
		int pin_attempt = 0;
		int is_ajax = 0;
		char status_line[160];

		rx_len = 0;
		memset(rx_text, 0, sizeof(rx_text));
		WIFI_ReceiveData(0, rx_text, sizeof(rx_text) - 1, &rx_len, 250);
		if (rx_len == 0) {
			WIFI_ReceiveData(0, rx_text, sizeof(rx_text) - 1, &rx_len, 200);
		}

		if (rx_len > 0) {
			if (strstr((char *)rx_text, "GET /favicon.ico") != NULL) {
				const char *no_icon = "HTTP/1.1 204 No Content\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
				WIFI_SendData(0, (const uint8_t *)no_icon, (uint16_t)strlen(no_icon), &tx_len, 300);
				is_ajax = 1;
			}
			else if (strstr((char *)rx_text, "GET /S ") != NULL) {
				is_ajax = 1;
				if (system_state == STATE_LOCKED) {
					send_http_response("text/plain", "LOCKED");
				} else {
					format_status_line(status_line, sizeof(status_line));
					send_http_response("text/plain", status_line);
				}
			}
			else {
				switch (system_state) {
				case STATE_LOCKED:
					if (strstr((char *)rx_text, "GET /UNLOCK?pin=" VEHICLE_PIN) != NULL) {
						system_state = STATE_UNLOCKED;
						drive_mode = "STOP";
						pin_len = 0;
						distance_cm = sensors_get_distance_cm();
						wheel_rpm   = sensors_get_rpm();
						colour_str  = sensors_get_colour();
						sd_mounted  = sensors_get_sd_mounted();
						sd_rows     = sensors_get_sd_rows();
						sensors_send_state(STATE_UNLOCKED);
						sensors_send_motor("STOP");
						sensors_send_distance(distance_cm);
						pin_attempt = 1;
					}
					else if (strstr((char *)rx_text, "GET /UNLOCK?pin=") != NULL) {
						pin_len = 0;
						pin_attempt = -1;
					}
					break;

				case STATE_UNLOCKED:
					if (strstr((char *)rx_text, "GET /M=") != NULL) {
						is_ajax = 1;
						if (strstr((char *)rx_text, "GET /M=CLR") != NULL) {
							sensors_send_motor("CLR");
						} else {
							if (strstr((char *)rx_text, "GET /M=FWD") != NULL)        drive_mode = "FWD";
							else if (strstr((char *)rx_text, "GET /M=REV") != NULL)   drive_mode = "REV";
							else if (strstr((char *)rx_text, "GET /M=LEFT") != NULL)  drive_mode = "LEFT";
							else if (strstr((char *)rx_text, "GET /M=RIGHT") != NULL) drive_mode = "RIGHT";
							else if (strstr((char *)rx_text, "GET /M=AUTO") != NULL)  drive_mode = "AUTO";
							else if (strstr((char *)rx_text, "GET /M=LINE") != NULL)  drive_mode = "LINE";
							else                                                      drive_mode = "STOP";

							sensors_send_motor(drive_mode);
							HAL_GPIO_WritePin(LED2_GPIO_Port, LED2_Pin,
									(strcmp(drive_mode, "STOP") == 0) ? GPIO_PIN_RESET : GPIO_PIN_SET);
							display_use(system_state, distance_cm, wheel_rpm, colour_str, drive_mode, sd_mounted, sd_rows);
						}

						format_status_line(status_line, sizeof(status_line));
						send_http_response("text/plain", status_line);
					}
					else if (strstr((char *)rx_text, "GET /LOCK") != NULL) {
						system_state = STATE_LOCKED;
						drive_mode = "STOP";
						pin_len = 0;
						sensors_send_motor("STOP");
						sensors_send_state(STATE_LOCKED);
						HAL_GPIO_WritePin(LED2_GPIO_Port, LED2_Pin, GPIO_PIN_RESET);
						display_use(system_state, distance_cm, wheel_rpm, colour_str, drive_mode, sd_mounted, sd_rows);
					}
					break;
				}

				if (!is_ajax) {
					if (system_state == STATE_LOCKED) {
						snprintf(html_body, sizeof(html_body),
								"<meta name=viewport content='width=device-width'>"
								"<h2>Vehicle Security Gate</h2>"
								"<p>STATUS: LOCKED</p>"
								"<form action=/UNLOCK method=GET>"
								"PIN: <input type=password name=pin>"
								"<input type=submit value=Unlock>"
								"</form>"
								"<script>history.replaceState(0,'','/');"
								"setInterval(()=>{if(document.activeElement.tagName!='INPUT')"
								"fetch('/S').then(r=>r.text()).then(t=>{if(t!='LOCKED')location='/'},()=>0)},1000)</script>");
					} else {
						format_status_line(status_line, sizeof(status_line));
						snprintf(html_body, sizeof(html_body),
								"<meta name=viewport content='width=device-width'>"
								"<style>body{font:16px sans-serif;text-align:center}button{width:82px;height:44px;margin:3px}</style>"
								"<h2>Vehicle Control</h2>"
								"<p id=i>%s</p>"
								"<div id=p><button value=FWD>FWD</button><br>"
								"<button value=LEFT>LEFT</button>"
								"<button value=STOP>STOP</button>"
								"<button value=RIGHT>RIGHT</button><br>"
								"<button value=REV>REV</button>"
								"<p><button value=AUTO>AUTO</button>"
								"<button value=LINE>LINE</button>"
								"<button value=CLR>CLR</button><br>"
								"<a href=/LOCK><button>LOCK</button></a></p></div>"
								"<script>history.replaceState(0,'','/');var b=0,q=0,i=document.getElementById('i');"
								"function r(u,k){b=1;fetch(u).then(x=>x.text()).then(s=>{if(s=='LOCKED')location='/';else if(s)i.innerHTML=s},()=>{if(k)q=k})"
								".then(()=>{b=0;if(q){var n=q;q=0;r('/M='+n,0)}})}"
								"document.getElementById('p').onclick=e=>{var v=e.target.value;if(v){if(b)q=v;else r('/M='+v,v)}};"
								"setInterval(()=>{if(!b)r('/S',0)},2000)</script>",
								status_line);
					}
					send_http_response("text/html", html_body);
				}
			}
		}

		if (WIFI_CloseServerConnection(0) != WIFI_STATUS_OK) {
			WIFI_StopServer(0);
			WIFI_StartServer(0, WIFI_TCP_PROTOCOL, 3, "http", 80);
		}

		if (pin_attempt == 1) {
			display_pin_result(1);
			display_use(system_state, distance_cm, wheel_rpm, colour_str, drive_mode, sd_mounted, sd_rows);
		} else if (pin_attempt == -1) {
			display_pin_result(0);
			display_use(system_state, distance_cm, wheel_rpm, colour_str, drive_mode, sd_mounted, sd_rows);
		}
	}
	else if (server_status == WIFI_STATUS_ERROR) {
		WIFI_StopServer(0);
		WIFI_StartServer(0, WIFI_TCP_PROTOCOL, 3, "http", 80);
	}
	/* 5. Check once every 3000 ms if hotspot disconnected */
	else if (HAL_GetTick() - last_wifi_tick >= 3000) {
		last_wifi_tick = HAL_GetTick();

		if (WIFI_GetIP_Address(IP_Addr, 4) != WIFI_STATUS_OK &&
				WIFI_GetIP_Address(IP_Addr, 4) != WIFI_STATUS_OK) {
			wifi_fail_count++;
		} else {
			wifi_fail_count = 0;
		}

		if (wifi_fail_count >= 2) {
			wifi_fail_count = 0;
			drive_mode = "STOP";
			sensors_send_motor("STOP");
			HAL_GPIO_WritePin(LED2_GPIO_Port, LED2_Pin, GPIO_PIN_RESET);
			display_wifi_disconnected(WIFI_SSID);

			wifi_online = start_wifi_server();
			pin_len = 0;
			if (wifi_online) {
				display_wifi_connected(IP_Addr);
			} else {
				display_wifi_offline();
			}
			display_use(system_state, distance_cm, wheel_rpm, colour_str, drive_mode, sd_mounted, sd_rows);
		}
	}
}

void telemetry_off(void)
{
	if (wifi_online) {
		WIFI_StopServer(0);
		WIFI_Disconnect();
		wifi_online = 0;
	}
}
