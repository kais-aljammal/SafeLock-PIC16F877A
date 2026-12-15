#include <xc.h>
#include "keypad.h"
#include "config.h"

#define AMBIGUOUS '?'

static char candidate;
static uint8_t samples;
static uint8_t last_scan;
static uint8_t blocked;

/* Set column pins high, keep row and RB0 pins as inputs, and ground unused RB1..RB3. */
void keypad_init(void)
{
    TRISA = 0x3F;
    PORTA = KEYPAD_COL_MASK;
    TRISA = KEYPAD_COL_TRIS;
    TRISB = 0xF1;               /* RB0 emergency + RB4..RB7 rows are inputs */
    OPTION_REGbits.nRBPU = 1;   /* External 10k pull-ups R2..R6 handle rows and RB0 */
    blocked = 1;
    candidate = 0;
    samples = 0;
    last_scan = TMR1H;
}

/* Scan matrix one column at a time; return 0 if none or '?' if two keys overlap. */
static char scan(void)
{
    static const char keys[4][KEYPAD_COLUMNS] = {
#if SAFELOCK_PROFILE_PROTEUS
        {'1', '2', '3'},
        {'4', '5', '6'},
        {'7', '8', '9'},
        {'*', '0', '#'}
#else
        {'1', '2', '3', 'A'},
        {'4', '5', '6', 'B'},
        {'7', '8', '9', 'C'},
        {'*', '0', '#', 'D'}
#endif
    };
    uint8_t col, row;
    char found = 0;

    for (col = 0; col < KEYPAD_COLUMNS; ++col) {
        /* Float inactive columns and drive only the active column LOW. */
        TRISA = (uint8_t)(0x3Fu ^ (1u << col));
        PORTA = 0;
        __delay_us(20);
        uint8_t rows = (uint8_t)(~PORTB) >> 4;

        /* Drive columns back HIGH before re-enabling them to avoid contention. */
        PORTA = KEYPAD_COL_MASK;
        TRISA = KEYPAD_COL_TRIS;
        __delay_us(5);

        for (row = 0; row < 4u; ++row) {
            if (rows & 1u) {
                if (found)
                    return AMBIGUOUS;
                found = keys[row][col];
            }
            rows >>= 1;
        }
    }
    return found;
}

/* Poll and debounce keypad using Timer1 high byte (1 count = 256 us). */
KeyAction keypad_poll(uint8_t enabled, char *digit)
{
    uint8_t now = TMR1H;
    if ((uint8_t)(now - last_scan) < KEYPAD_SCAN_COUNTS)
        return KEY_NONE;
    last_scan = now;

    char key = scan();

    /* Block keys pressed while busy/locked out so they don't carry over. */
    if (key && !enabled)
        blocked = 1;

    /* Reset debounce counter whenever the raw reading changes. */
    if (key != candidate) {
        if (key == AMBIGUOUS || (candidate && key))
            blocked = 1;
        candidate = key;
        samples = 1;
        return KEY_NONE;
    }

    /* Wait for enough matching samples before accepting press or release. */
    if (samples < KEYPAD_STABLE_SAMPLES) {
        ++samples;
        if (samples < KEYPAD_STABLE_SAMPLES)
            return KEY_NONE;
    }

    /* Full release clears the hold block for the next key press. */
    if (!key) {
        blocked = 0;
        return KEY_NONE;
    }

    /* Ignore held keys until released; fire once per press. */
    if (blocked)
        return KEY_NONE;
    blocked = 1;

    /* Translate physical label into a logical action. */
    if (key >= FIRST_DIGIT && key <= LAST_DIGIT) {
        *digit = key;
        return DIGIT;
    }
#if SAFELOCK_PROFILE_PROTEUS
    switch (key) {
        case '9': return SUBMIT;
        case '*': return CLEAR;
        case '#': return CHANGE;
        case '0': return LOCK;
        default:  return KEY_NONE;
    }
#else
    switch (key) {
        case 'A': return SUBMIT;
        case 'B': return CLEAR;
        case 'C': return CHANGE;
        case 'D': return LOCK;
        default:  return KEY_NONE;
    }
#endif
}
