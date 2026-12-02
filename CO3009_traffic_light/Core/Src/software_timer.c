#include "software_timer.h"
#include "scheduler.h"

/* Đếm theo tick thực của TIM2 (SCH_Get_Tick) thay vì theo số lần timer_run được gọi.
 * Nếu một task khác chạy lâu hơn 1 tick (vd. LCD ghi lại cả 2 dòng qua I2C ~15 ms),
 * timer_run bị gọi trễ nhưng sẽ trừ đúng số tick đã trôi qua, nên thời gian đèn không bị chậm dần. */
static uint32_t timer_counter[NUM_TIMERS];
static uint32_t last_tick = 0;
uint8_t timer_flag[NUM_TIMERS];

void setTimer(uint8_t idx, uint32_t ms)
{
    if (idx >= NUM_TIMERS) return;
    timer_counter[idx] = (ms + SCH_TICK_MS - 1) / SCH_TICK_MS;
    timer_flag[idx] = (timer_counter[idx] == 0) ? 1 : 0;
}

uint8_t isTimerExpired(uint8_t idx)
{
    return (idx < NUM_TIMERS) ? timer_flag[idx] : 0;
}

uint32_t getTimerRemainingSec(uint8_t idx)
{
    if (idx >= NUM_TIMERS) return 0;
    return (timer_counter[idx] * SCH_TICK_MS + 999) / 1000;
}

void timer_run(void)
{
    uint32_t now = SCH_Get_Tick();
    uint32_t elapsed = now - last_tick;      /* thường = 1; > 1 khi có tick bị lỡ. Phép trừ không dấu vẫn đúng khi tràn số */
    last_tick = now;
    if (elapsed == 0) return;

    for (uint8_t i = 0; i < NUM_TIMERS; i++) {
        if (timer_counter[i] > 0) {
            if (timer_counter[i] <= elapsed) {
                timer_counter[i] = 0;
                timer_flag[i] = 1;
            } else {
                timer_counter[i] -= elapsed;
            }
        }
    }
}
