#include "line_follow.h"
#include "motors.h"
#include <string.h>

#define PENDING_YELLOW_LEFT   0U
#define PENDING_CORNER_LEFT   1U
#define PENDING_CORNER_RIGHT  2U

static uint8_t  line_state        = LINE_TRACK;
static uint32_t line_timer        = 0U;
static uint8_t  pending_turn      = PENDING_YELLOW_LEFT;
static bool     corner_first_left = true;
static uint32_t uturn_min_ms      = UTURN_FROM_DEADEND_MS;

void line_follow_reset(void)
{
    line_state        = LINE_TRACK;
    line_timer        = HAL_GetTick();
    pending_turn      = PENDING_YELLOW_LEFT;
    corner_first_left = true;
    uturn_min_ms      = UTURN_FROM_DEADEND_MS;
}

uint8_t line_follow_get_state(void)
{
    return line_state;
}

const char* line_follow_state_name(void)
{
    switch (line_state) {
    case LINE_TRACK:        return "TRK";
    case LINE_CREEP:        return "CRP";
    case LINE_CORNER_TRY1:  return "C1";
    case LINE_CORNER_TRY2:  return "C2";
    case LINE_JUNC_TURN:    return "JT";
    case LINE_SEARCH_LEFT:  return "SL";
    case LINE_SEARCH_RIGHT: return "SR";
    case LINE_UTURN:        return "UTN";
    case LINE_LOST:         return "LOST";
    case LINE_STOPPED:      return "STOP";
    default:                return "?";
    }
}

static void start_creep(uint8_t turn_type, uint32_t now)
{
    pending_turn = turn_type;
    line_timer   = now;
    line_state   = LINE_CREEP;
    motors_fwd(LINE_FWD_PWM);
}

static void enter_pending_turn(uint32_t now)
{
    line_timer = now;
    if (pending_turn == PENDING_YELLOW_LEFT) {
        motors_left(LINE_TURN_PWM);
        line_state = LINE_JUNC_TURN;
    } else if (pending_turn == PENDING_CORNER_LEFT) {
        corner_first_left = true;
        motors_left(LINE_TURN_PWM);
        line_state = LINE_CORNER_TRY1;
    } else {
        corner_first_left = false;
        motors_right(LINE_TURN_PWM);
        line_state = LINE_CORNER_TRY1;
    }
}

void line_follow_use(const char *colour, bool front_blocked)
{
    uint32_t now = HAL_GetTick();

    if (line_state == LINE_STOPPED) {
        motors_stop();
        return;
    }

    bool is_stop   = (strcmp(colour, COLOUR_STOP)   == 0);
    bool is_white  = (strcmp(colour, COLOUR_LINE)   == 0);
    bool is_yellow = (strcmp(colour, COLOUR_YELLOW) == 0);
    bool is_green  = (strcmp(colour, COLOUR_GREEN)  == 0);
    bool is_blue   = (strcmp(colour, COLOUR_BLUE)   == 0);

    // Halt immediately whenever RED finish pad is reached
    if (is_stop) {
        motors_stop();
        line_state = LINE_STOPPED;
        return;
    }

    switch (line_state) {
    case LINE_TRACK:
        if (front_blocked) {
            // Obstacle blocking this maze branch -> 180-deg U-turn to backtrack
            uturn_min_ms = UTURN_FROM_TAPE_MS;
            line_timer   = now;
            line_state   = LINE_UTURN;
            motors_right(LINE_TURN_PWM);
        } else if (is_yellow) {
            // 4-way '+' crossroad -> Left-Hand Rule (optimal from bottom-left & upper maze)
            start_creep(PENDING_YELLOW_LEFT, now);
        } else if (is_green) {
            // L-corner -> try Left 90 deg first, sweep Right if BLACK
            start_creep(PENDING_CORNER_LEFT, now);
        } else if (is_blue) {
            // L-corner -> try Right 90 deg first, sweep Left if BLACK
            start_creep(PENDING_CORNER_RIGHT, now);
        } else if (is_white) {
            motors_fwd(LINE_FWD_PWM);
        } else {
            motors_left(LINE_TURN_PWM);
            line_timer = now;
            line_state = LINE_SEARCH_LEFT;
        }
        break;

    case LINE_CREEP:
        if (front_blocked || (uint32_t)(now - line_timer) >= JUNC_CREEP_MS) {
            enter_pending_turn(now);
        } else {
            motors_fwd(LINE_FWD_PWM);
        }
        break;

    case LINE_CORNER_TRY1:
        // Primary >90-deg sweep; lock onto WHITE (or YELLOW) exit leg
        if ((uint32_t)(now - line_timer) >= CORNER_MIN_MS && (is_white || is_yellow)) {
            motors_fwd(LINE_FWD_PWM);
            line_state = LINE_TRACK;
        } else if ((uint32_t)(now - line_timer) >= CORNER_TRY1_MS) {
            // Only BLACK on primary side -> corner bends the opposite way
            if (corner_first_left) motors_right(LINE_TURN_PWM);
            else                   motors_left(LINE_TURN_PWM);
            line_timer = now;
            line_state = LINE_CORNER_TRY2;
        } else {
            if (corner_first_left) motors_left(LINE_TURN_PWM);
            else                   motors_right(LINE_TURN_PWM);
        }
        break;

    case LINE_CORNER_TRY2:
        // Opposite sweep across nose onto the true WHITE exit leg (wait 180 ms to clear corner)
        if ((uint32_t)(now - line_timer) >= 180U && (is_white || is_yellow)) {
            motors_fwd(LINE_FWD_PWM);
            line_state = LINE_TRACK;
        } else if ((uint32_t)(now - line_timer) >= CORNER_TRY2_MS) {
            // Re-center via drift search rather than spinning onto incoming 180-deg line
            motors_left(LINE_TURN_PWM);
            line_timer = now;
            line_state = LINE_SEARCH_LEFT;
        } else {
            if (corner_first_left) motors_right(LINE_TURN_PWM);
            else                   motors_left(LINE_TURN_PWM);
        }
        break;

    case LINE_JUNC_TURN:
        // Left-Hand Rule 90-deg turn at YELLOW '+' crossroad
        if ((uint32_t)(now - line_timer) >= JUNC_MIN_MS && (is_white || is_green || is_blue)) {
            motors_fwd(LINE_FWD_PWM);
            line_state = LINE_TRACK;
        } else if ((uint32_t)(now - line_timer) >= JUNC_MAX_MS) {
            motors_right(LINE_TURN_PWM);
            line_timer = now;
            line_state = LINE_SEARCH_RIGHT;
        } else {
            motors_left(LINE_TURN_PWM);
        }
        break;

    case LINE_SEARCH_LEFT:
        if (front_blocked) {
            uturn_min_ms = UTURN_FROM_DEADEND_MS;
            line_timer   = now;
            line_state   = LINE_UTURN;
            motors_right(LINE_TURN_PWM);
        } else if (is_yellow) {
            start_creep(PENDING_YELLOW_LEFT, now);
        } else if (is_green) {
            start_creep(PENDING_CORNER_LEFT, now);
        } else if (is_blue) {
            start_creep(PENDING_CORNER_RIGHT, now);
        } else if (is_white) {
            motors_fwd(LINE_FWD_PWM);
            line_state = LINE_TRACK;
        } else if ((uint32_t)(now - line_timer) >= SEARCH_LEFT_MS) {
            motors_right(LINE_TURN_PWM);
            line_timer = now;
            line_state = LINE_SEARCH_RIGHT;
        } else {
            motors_left(LINE_TURN_PWM);
        }
        break;

    case LINE_SEARCH_RIGHT:
        if (front_blocked) {
            uturn_min_ms = UTURN_FROM_DEADEND_MS;
            line_timer   = now;
            line_state   = LINE_UTURN;
            motors_right(LINE_TURN_PWM);
        } else if (is_yellow) {
            start_creep(PENDING_YELLOW_LEFT, now);
        } else if (is_green) {
            start_creep(PENDING_CORNER_LEFT, now);
        } else if (is_blue) {
            start_creep(PENDING_CORNER_RIGHT, now);
        } else if (is_white) {
            motors_fwd(LINE_FWD_PWM);
            line_state = LINE_TRACK;
        } else if ((uint32_t)(now - line_timer) >= SEARCH_RIGHT_MS) {
            // Neither left nor right found tape -> dead-end stub! Complete 180-deg U-turn
            uturn_min_ms = UTURN_FROM_DEADEND_MS;
            line_timer   = now;
            line_state   = LINE_UTURN;
            motors_right(LINE_TURN_PWM);
        } else {
            motors_right(LINE_TURN_PWM);
        }
        break;

    case LINE_UTURN:
        if ((uint32_t)(now - line_timer) >= uturn_min_ms && (is_white || is_yellow)) {
            motors_fwd(LINE_FWD_PWM);
            line_state = LINE_TRACK;
        } else if ((uint32_t)(now - line_timer) >= UTURN_MAX_MS) {
            motors_stop();
            line_state = LINE_LOST;
        } else {
            motors_right(LINE_TURN_PWM);
        }
        break;

    case LINE_LOST:
    default:
        if (is_white) {
            motors_fwd(LINE_FWD_PWM);
            line_state = LINE_TRACK;
        } else {
            motors_stop();
        }
        break;
    }
}
