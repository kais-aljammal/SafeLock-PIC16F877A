#include <xc.h>
#include "buzzer.h"
#include "timer.h"

#define SHORT_TICKS 5u          /* 100 ms beep / gap */
#define LONG_TICKS 20u          /* 400 ms wrong-PIN beep */
#define EMERGENCY_TICKS 13u     /* 260 ms emergency beep */

static uint16_t started;
static uint8_t remaining, duration;

/* Configure CCP1 + Timer2 for hardware PWM on RC2 (default 2 kHz, muted). */
void buzzer_init(void)
{
    PR2 = 124;
    CCPR1L = 0;
    CCP1CON = 0x0C;             /* CCP1 in PWM mode */
    T2CON = 0x05;               /* Timer2 on, 1:4 prescaler (250 kHz clock) */
}

/* Start a non-blocking tone pattern, replacing any currently playing sound. */
void buzzer_play(Sound sound, uint16_t now)
{
    started = now;
    CCPR1L = 0;
    remaining = 0;
    if (sound == SILENT)
        return;

    TMR2 = 0;
    PR2 = (sound == EMERGENCY_SOUND) ? 249u : 124u; /* 1 kHz emergency, 2 kHz normal */
    duration = SHORT_TICKS;
    if (sound == EMERGENCY_SOUND)
        duration = EMERGENCY_TICKS;
    else if (sound == WRONG_SOUND)
        duration = LONG_TICKS;
    else if (sound == UNLOCK_SOUND)
        remaining = 1;          /* 2 short beeps total */
    else if (sound == SAVED_SOUND)
        remaining = 2;          /* 3 short beeps total */

    CCPR1L = (uint8_t)(PR2 >> 1); /* ~50% duty cycle */
}

/* Advance multi-beep gaps and turn off PWM when each tone finishes. */
void buzzer_update(uint16_t now)
{
    if (ELAPSED(now, started) < duration)
        return;
    if (CCPR1L != 0u) {
        CCPR1L = 0;
        started = now;          /* Start silent gap between beeps */
    } else if (remaining != 0u) {
        --remaining;
        CCPR1L = (uint8_t)(PR2 >> 1);
        started = now;
    }
}
