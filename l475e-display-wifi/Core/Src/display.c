#include "display.h"
#include <stdio.h>
#include <string.h>

static char lcd_text[32];
static int prev_screen_state = -1;
static int prev_front_cm = -999;
static int prev_rpm      = -999;
static char prev_colour[16] = "";
static char prev_mode[16]   = "";
static int prev_sd_mounted  = -999;
static uint32_t prev_sd_rows = 0xFFFFFFFFUL;

void display_on(void) {
	ST7789_Init();
	ST7789_Fill_Color(BLACK);
	ST7789_WriteString(10, 20, "Vehicle Dashboard", Font_11x18, CYAN, BLACK);
	prev_screen_state = -1;
}

void display_wifi_connecting(const char *ssid) {
	ST7789_Fill_Color(BLACK);
	ST7789_WriteString(10, 20, "Vehicle Dashboard", Font_11x18, CYAN, BLACK);
	ST7789_WriteString(10, 50, "Wi-Fi: Connecting...", Font_11x18, YELLOW, BLACK);
	snprintf(lcd_text, sizeof(lcd_text), "SSID: %.22s", ssid);
	ST7789_WriteString(10, 75, lcd_text, Font_11x18, WHITE, BLACK);
	prev_screen_state = -1;
}

void display_wifi_attempt(int attempt, int max_attempts) {
	snprintf(lcd_text, sizeof(lcd_text), "Attempt %d of %d...  ", attempt, max_attempts);
	ST7789_WriteString(10, 130, lcd_text, Font_11x18, CYAN, BLACK);
}

void display_wifi_disconnected(const char *ssid) {
	ST7789_Fill_Color(BLACK);
	ST7789_WriteString(10, 20, "Vehicle Dashboard", Font_11x18, CYAN, BLACK);
	ST7789_WriteString(10, 50, "Wi-Fi Disconnected", Font_11x18, RED, BLACK);
	ST7789_WriteString(10, 75, "Retrying...", Font_11x18, YELLOW, BLACK);
	snprintf(lcd_text, sizeof(lcd_text), "SSID: %.22s", ssid);
	ST7789_WriteString(10, 100, lcd_text, Font_11x18, WHITE, BLACK);
	prev_screen_state = -1;
}

void display_wifi_connected(uint8_t ip[4]) {
	ST7789_Fill_Color(BLACK);
	ST7789_WriteString(10, 20, "Vehicle Dashboard", Font_11x18, CYAN, BLACK);
	ST7789_WriteString(10, 40, "Wi-Fi: Connected!", Font_11x18, GREEN, BLACK);
	snprintf(lcd_text, sizeof(lcd_text), "IP: %u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
	ST7789_WriteString(10, 60, lcd_text, Font_11x18, WHITE, BLACK);
	prev_screen_state = -1;
}

void display_wifi_offline(void) {
	ST7789_Fill_Color(BLACK);
	ST7789_WriteString(10, 20, "Vehicle Dashboard", Font_11x18, CYAN, BLACK);
	ST7789_WriteString(10, 40, "Wi-Fi: Offline", Font_11x18, YELLOW, BLACK);
	ST7789_WriteString(10, 60, "Keypad Local Mode", Font_11x18, WHITE, BLACK);
	prev_screen_state = -1;
}

void display_pin_result(int is_correct) {
	ST7789_Fill(0, 80, 239, 239, BLACK);

	if (is_correct) {
		ST7789_WriteString(10, 100, "PIN CONFIRMED", Font_16x26, GREEN, BLACK);
	} else {
		ST7789_WriteString(10, 100, "Incorrect PIN", Font_16x26, RED, BLACK);
	}

	prev_screen_state = -1;
	HAL_Delay(2000);
}

void display_pin_progress(int digits_entered) {
	char mask[5] = "____";
	for (int i = 0; i < digits_entered && i < 4; i++) {
		mask[i] = '*';
	}
	snprintf(lcd_text, sizeof(lcd_text), "PIN: %s", mask);
	ST7789_WriteString(10, 160, lcd_text, Font_16x26, WHITE, BLACK);
}

void display_use(int system_state, int front_cm, int rpm, const char *colour, const char *mode,
                 int sd_mounted, uint32_t sd_rows) {
	/* Clear lower half of screen only when switching between LOCKED and UNLOCKED */
	if (system_state != prev_screen_state) {
		ST7789_Fill(0, 80, 239, 239, BLACK);
		prev_screen_state = system_state;
		prev_front_cm = -999;
		prev_rpm      = -999;
		prev_colour[0] = '\0';
		prev_mode[0]   = '\0';
		prev_sd_mounted = -999;
		prev_sd_rows    = 0xFFFFFFFFUL;

		if (system_state == STATE_LOCKED) {
			ST7789_WriteString(10, 90, "STATUS: LOCKED", Font_16x26, RED, BLACK);
			ST7789_WriteString(10, 125, "Enter PIN to Unlock", Font_11x18, YELLOW, BLACK);
			ST7789_WriteString(10, 160, "PIN: ____", Font_16x26, WHITE, BLACK);
		}
	}

	/* When UNLOCKED, redraw only the lines whose values changed */
	if (system_state == STATE_UNLOCKED) {
		char raw[32];

		/* Row 1: Front distance (turns RED if closer than 20 cm) */
		if (front_cm != prev_front_cm) {
			prev_front_cm = front_cm;
			uint16_t col = (front_cm > 0 && front_cm < FRONT_WARN_CM) ? RED : WHITE;
			if (front_cm < 0) {
				snprintf(raw, sizeof(raw), "Front: --- cm");
			} else {
				snprintf(raw, sizeof(raw), "Front: %d cm", front_cm);
			}
			snprintf(lcd_text, sizeof(lcd_text), "%-19.19s", raw);
			ST7789_WriteString(10, 90, lcd_text, Font_11x18, col, BLACK);
		}

		/* Row 2: Wheel speed in RPM */
		if (rpm != prev_rpm) {
			prev_rpm = rpm;
			if (rpm < 0) {
				snprintf(raw, sizeof(raw), "Speed: --- RPM");
			} else {
				snprintf(raw, sizeof(raw), "Speed: %d RPM", rpm);
			}
			snprintf(lcd_text, sizeof(lcd_text), "%-19.19s", raw);
			ST7789_WriteString(10, 120, lcd_text, Font_11x18, WHITE, BLACK);
		}

		/* Row 3: Floor colour sensor */
		if (strcmp(colour, prev_colour) != 0) {
			strncpy(prev_colour, colour, sizeof(prev_colour) - 1);
			prev_colour[sizeof(prev_colour) - 1] = '\0';
			snprintf(raw, sizeof(raw), "Colour: %s", colour);
			snprintf(lcd_text, sizeof(lcd_text), "%-19.19s", raw);
			ST7789_WriteString(10, 150, lcd_text, Font_11x18, WHITE, BLACK);
		}

		/* Row 4: Current driving mode */
		if (strcmp(mode, prev_mode) != 0) {
			strncpy(prev_mode, mode, sizeof(prev_mode) - 1);
			prev_mode[sizeof(prev_mode) - 1] = '\0';
			snprintf(raw, sizeof(raw), "Mode: %s", mode);
			snprintf(lcd_text, sizeof(lcd_text), "%-19.19s", raw);
			ST7789_WriteString(10, 180, lcd_text, Font_11x18, WHITE, BLACK);
		}

		/* Row 5: Privacy-gated FAT32 SD Card Logger status */
		if (sd_mounted != prev_sd_mounted || sd_rows != prev_sd_rows) {
			prev_sd_mounted = sd_mounted;
			prev_sd_rows    = sd_rows;
			uint16_t sd_col = WHITE;
			if (sd_mounted == 1) {
				sd_col = GREEN;
				snprintf(raw, sizeof(raw), "SD: LOG (%lu)", (unsigned long)sd_rows);
			} else if (sd_mounted == 0) {
				sd_col = YELLOW;
				snprintf(raw, sizeof(raw), "SD: NO CARD");
			} else {
				snprintf(raw, sizeof(raw), "SD: ---");
			}
			snprintf(lcd_text, sizeof(lcd_text), "%-19.19s", raw);
			ST7789_WriteString(10, 210, lcd_text, Font_11x18, sd_col, BLACK);
		}
	}
}

void display_off(void) {
	uint8_t cmd_dispoff = ST7789_DISPOFF;
	uint8_t cmd_slpin = ST7789_SLPIN;

	ST7789_Fill_Color(BLACK);

	ST7789_Select();
	ST7789_DC_Clr();
	HAL_SPI_Transmit(&ST7789_SPI_PORT, &cmd_dispoff, 1, HAL_MAX_DELAY);
	HAL_SPI_Transmit(&ST7789_SPI_PORT, &cmd_slpin, 1, HAL_MAX_DELAY);
	ST7789_UnSelect();
}
