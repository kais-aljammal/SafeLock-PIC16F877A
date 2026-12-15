#include <xc.h>
#include "config.h"
#include "timer.h"
#include "emergency.h"

static volatile uint8_t edge;   /* Latched by RB0 falling-edge ISR */
static uint8_t held, last_low;
static uint16_t changed;

/* Enable active-low external interrupt on RB0/INT. */
void emergency_init(void)
{
    OPTION_REGbits.INTEDG = 0;  /* Falling edge trigger */
    INTCONbits.INTF = 0;
    INTCONbits.INTE = 1;
}

/* Short ISR hook: latch the edge and return immediately. */
void emergency_isr(void)
{
    edge = 1;
}

/* Handle a button already held down at boot: allow entry, block accidental exit. */
void emergency_recover(uint8_t already_active)
{
    if (!PORTBbits.RB0) {
        held = already_active;
        edge = 1;
    }
}

/* Return 1 while an unconfirmed RB0 press/edge is waiting to be debounced. */
uint8_t emergency_pending(void)
{
    return !held && (edge || INTCONbits.INTF || !PORTBbits.RB0);
}

/* Debounce RB0 in the main loop and fire once per stable press after release. */
uint8_t emergency_poll(uint16_t now)
{
    uint8_t low = !PORTBbits.RB0;
    if (low != last_low) {
        last_low = low;
        changed = now;
        return 0;
    }
    if (ELAPSED(now, changed) < DEBOUNCE_TICKS)
        return 0;
    if (!low) {
        held = 0;
        /* Re-check RB0 after clearing latch so a concurrent edge isn't lost. */
        edge = 0;
        if (!PORTBbits.RB0)
            edge = 1;
    } else if (edge && !held) {
        held = 1;
        return 1;
    }
    return 0;
}
