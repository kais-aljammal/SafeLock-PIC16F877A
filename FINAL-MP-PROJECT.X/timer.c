#include "timer.h"

/* Incremented every 20 ms inside servo_compare_isr(). */
volatile uint16_t frame_ticks;

/* Read 16-bit frame_ticks atomically by repeating if an ISR fired mid-read. */
uint16_t timer_now(void)
{
    uint16_t snapshot;
    do {
        snapshot = frame_ticks;
    } while (snapshot != frame_ticks);
    return snapshot;
}
