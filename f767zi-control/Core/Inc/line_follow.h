#ifndef LINE_FOLLOW_H
#define LINE_FOLLOW_H

#include <stdint.h>
#include <stdbool.h>

// Line mode motor speeds (0 to 65535)
#define LINE_FWD_PWM          22500U
#define LINE_TURN_PWM         37000U    // Higher torque to overcome foam-mat skid friction

// Arena track colours
#define COLOUR_LINE           "WHITE"
#define COLOUR_BG             "BLACK"
#define COLOUR_YELLOW         "YELLOW"  // 4-way '+' crossroad (Left-Hand Rule)
#define COLOUR_BLUE           "BLUE"    // 90-deg L-corner (try Right first, then Left)
#define COLOUR_GREEN          "GREEN"   // 90-deg L-corner (try Left first, then Right)
#define COLOUR_STOP           "RED"     // Finish / Stop pad

// Timings calibrated to 37000U turn rate on EVA foam mats (ms)
#define JUNC_CREEP_MS         40U       // Keep wheel pivot slightly behind vertex
#define SEARCH_LEFT_MS        450U      // ~55-deg left drift check on BLACK
#define SEARCH_RIGHT_MS       950U      // ~60-deg right drift check before declaring dead-end
#define CORNER_MIN_MS         200U      // Clear corner sticker before locking onto WHITE
#define CORNER_TRY1_MS        720U      // ~100-deg primary sweep (stops well short of 180-deg incoming line!)
#define CORNER_TRY2_MS        1500U     // Reverse sweep across nose to opposite 90-deg leg (<180 deg)
#define JUNC_MIN_MS           280U      // Clear straight WHITE arm at YELLOW '+' crossroad
#define JUNC_MAX_MS           1100U     // 90-deg turn window at YELLOW '+'
#define UTURN_FROM_TAPE_MS    550U      // Clear forward WHITE tape when U-turning from obstacle
#define UTURN_FROM_DEADEND_MS 120U      // Already on BLACK after SEARCH_RIGHT dead-end
#define UTURN_MAX_MS          2600U     // Full 180-deg U-turn window on grippy foam

// Maze & line states
#define LINE_TRACK            0U
#define LINE_CREEP            1U
#define LINE_CORNER_TRY1      2U
#define LINE_CORNER_TRY2      3U
#define LINE_JUNC_TURN        4U
#define LINE_SEARCH_LEFT      5U
#define LINE_SEARCH_RIGHT     6U
#define LINE_UTURN            7U
#define LINE_LOST             8U
#define LINE_STOPPED          9U

// Functions
void line_follow_reset(void);
void line_follow_use(const char *colour, bool front_blocked);
uint8_t line_follow_get_state(void);
const char* line_follow_state_name(void);

#endif
