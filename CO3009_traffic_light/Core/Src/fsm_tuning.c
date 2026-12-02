#include "fsm_tuning.h"
#include "global.h"
#include "fsm_automatic.h"
#include "button.h"
#include "lcd.h"
#include "ui.h"
#include <stdio.h>

/* Chế độ chỉnh thời gian.
 * Luôn giữ RED = YELLOW + GREEN, nên mọi bộ giá trị đang chỉnh đều hợp lệ:
 *   - chỉnh RED    : YELLOW giữ nguyên, GREEN = RED - YELLOW
 *   - chỉnh YELLOW : GREEN giữ nguyên,  RED   = YELLOW + GREEN
 *   - chỉnh GREEN  : YELLOW giữ nguyên, RED   = YELLOW + GREEN
 * Ràng buộc: YELLOW >= 2, GREEN >= 3, RED <= 99 (=> 5 <= RED <= 99).
 * +/- quay vòng trong khoảng hợp lệ của màu đang chỉnh. Giữ nút +/- để tăng/giảm nhanh.
 * Save: áp dụng ngay (pha hiện tại chạy lại với thời gian mới). Back: bỏ giá trị đang chỉnh. */

typedef enum { TUNE_SELECT = 0, TUNE_EDIT } TuneLevel_t;
enum { IDX_R = 0, IDX_Y, IDX_G };

static TuneLevel_t level;
static uint8_t sel;          /* màu đang chỉnh */
static uint8_t work[3];      /* bộ giá trị đang chỉnh (R, Y, G), luôn hợp lệ */

void fsm_tuning_enter(void)
{
    level = TUNE_SELECT;
    mode = MODE_TUNING;
    button_clear_events();
}

/* khoảng hợp lệ của màu đang chỉnh, tính theo màu được giữ nguyên */
static void limits(uint8_t *lo, uint8_t *hi)
{
    switch (sel) {
    case IDX_R: *lo = work[IDX_Y] + TIME_MIN_GREEN_S;  *hi = TIME_MAX_S;                 break;
    case IDX_Y: *lo = TIME_MIN_YELLOW_S;               *hi = TIME_MAX_S - work[IDX_G];   break;
    default:    *lo = TIME_MIN_GREEN_S;                *hi = TIME_MAX_S - work[IDX_Y];   break;
    }
}

static void step(int8_t dir)
{
    uint8_t lo, hi, v = work[sel];
    limits(&lo, &hi);
    if (dir > 0) v = (v >= hi) ? lo : (uint8_t)(v + 1);   /* quay vòng trong [lo, hi] */
    else         v = (v <= lo) ? hi : (uint8_t)(v - 1);
    work[sel] = v;
    if (sel == IDX_R) work[IDX_G] = work[IDX_R] - work[IDX_Y];
    else              work[IDX_R] = work[IDX_Y] + work[IDX_G];
}

static void start_edit(uint8_t s)
{
    sel = s;
    work[IDX_Y] = time_yellow;
    work[IDX_G] = time_green;
    /* phòng thủ: đưa về khoảng hợp lệ nếu giá trị hiện tại lệch */
    if (work[IDX_Y] < TIME_MIN_YELLOW_S) work[IDX_Y] = TIME_MIN_YELLOW_S;
    if (work[IDX_Y] > TIME_MAX_S - TIME_MIN_GREEN_S) work[IDX_Y] = TIME_MAX_S - TIME_MIN_GREEN_S;
    if (work[IDX_G] < TIME_MIN_GREEN_S) work[IDX_G] = TIME_MIN_GREEN_S;
    if (work[IDX_G] > TIME_MAX_S - work[IDX_Y]) work[IDX_G] = TIME_MAX_S - work[IDX_Y];
    work[IDX_R] = work[IDX_Y] + work[IDX_G];
    level = TUNE_EDIT;
}

static void draw(void)
{
    char row[24];
    if (level == TUNE_SELECT) {
        snprintf(row, sizeof row, "R=%02u Y=%02u G=%02u", time_red, time_yellow, time_green);
        lcd_print_row(0, row);
        lcd_print_row(1, "R   Y   G   BACK");
    } else {
        /* màu đang chỉnh nằm trong [ ], vd "R:06 Y:02 [G:04]" */
        static const char tag[3] = {'R', 'Y', 'G'};
        char f[3][8];
        for (uint8_t i = 0; i < 3; i++)
            snprintf(f[i], sizeof f[i], (i == sel) ? "[%c:%02u]" : "%c:%02u", tag[i], work[i]);
        snprintf(row, sizeof row, "%s %s %s", f[0], f[1], f[2]);
        lcd_print_row(0, row);
        lcd_print_row(1, "+   -  SAVE BACK");
    }
}

void fsm_tuning_run(void)
{
    if (ui_popup_active()) { button_clear_events(); return; }

    uint8_t p[NUM_BUTTONS];
    for (uint8_t i = 0; i < NUM_BUTTONS; i++) p[i] = isButtonPressed(i);
    uint8_t r1 = isButtonRepeat(BUTTON_1), r2 = isButtonRepeat(BUTTON_2);
    button_clear_events();

    if (level == TUNE_SELECT) {
        for (uint8_t i = 0; i < 3; i++) {
            if (p[i]) { start_edit(i); break; }
        }
        if (p[BUTTON_4]) {                       /* Back -> Auto */
            auto_screen = AUTO_SCREEN_MAIN;
            mode = MODE_AUTO;
            return;
        }
    } else {
        if (p[BUTTON_1] || r1) step(+1);         /* nhấn = 1 bước, giữ = lặp mỗi 200 ms */
        if (p[BUTTON_2] || r2) step(-1);
        if (p[BUTTON_3]) {                       /* Save: luôn hợp lệ -> áp dụng ngay */
            time_red = work[IDX_R]; time_yellow = work[IDX_Y]; time_green = work[IDX_G];
            fsm_automatic_restart_phase();       /* áp dụng ngay cho pha đang chạy */
            level = TUNE_SELECT;
            ui_popup("SAVED OK", "", 1000);
        }
        if (p[BUTTON_4]) level = TUNE_SELECT;    /* Back: bỏ giá trị đang chỉnh */
    }

    if (!ui_popup_active()) draw();
}
