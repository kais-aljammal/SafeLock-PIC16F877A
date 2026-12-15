#ifndef SAFELOCK_TIMER_H
#define SAFELOCK_TIMER_H

#include <stdint.h>

extern volatile uint16_t frame_ticks;
uint16_t timer_now(void);

/* Unsigned subtraction also works across the 65535 -> 0 rollover. */
#define ELAPSED(now, start) ((uint16_t)((now) - (start)))

#endif
