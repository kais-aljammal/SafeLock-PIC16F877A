#include <xc.h>
#include "config.h"
#include "servo.h"
#include "timer.h"

#define FRAME_US 20000u         /* Standard 50 Hz servo frame */
#define SET_ON_MATCH 0x08       /* CCP2 compare: set RC1 HIGH */
#define CLEAR_ON_MATCH 0x09     /* CCP2 compare: clear RC1 LOW */
#define INTERRUPT_ONLY 0x0A     /* CCP2 compare: software tick only */

static volatile uint8_t target; /* 0 = unset, 1 = locked, 2 = unlocked */
static uint16_t frame_start;

/* Start Timer1 at 1 us/tick and schedule CCP2 compare ticks every 20 ms. */
void servo_init(void)
{
    T1CON = 0;
    TMR1H = 0;
    TMR1L = 0;
    frame_start = FRAME_US;
    CCPR2H = (uint8_t)(FRAME_US >> 8);
    CCPR2L = (uint8_t)FRAME_US;
    CCP2CON = INTERRUPT_ONLY;
    PIR2bits.CCP2IF = 0;
    PIE2bits.CCP2IE = 1;
    T1CON = 0x01;               /* Fosc/4 with 1:1 prescaler = 1 MHz */
}

/* Update target position; atomic byte sampled on each frame start. */
void servo_set_target(uint8_t unlocked)
{
    target = unlocked ? 2u : 1u;
}

/* Alternate rising/falling RC1 edges in hardware compare for jitter-free pulses. */
void servo_compare_isr(void)
{
    uint16_t next;
    if (CCP2CON == SET_ON_MATCH) {
        ++frame_ticks;
        next = frame_start + ((target == 2u) ? SERVO_OPEN_US : SERVO_LOCK_US);
        CCP2CON = CLEAR_ON_MATCH;
    } else {
        /* Keep the 20 ms clock ticking even before a target is known. */
        if (CCP2CON == INTERRUPT_ONLY)
            ++frame_ticks;
        frame_start += FRAME_US;
        next = frame_start;
        if (target != 0u)
            CCP2CON = SET_ON_MATCH;
    }
    CCPR2H = (uint8_t)(next >> 8);
    CCPR2L = (uint8_t)next;
}
