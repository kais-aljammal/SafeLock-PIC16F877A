#ifndef SAFELOCK_KEYPAD_H
#define SAFELOCK_KEYPAD_H

#include <stdint.h>

/* Logical keypad actions used by app.c regardless of 4x3 or 4x4 layout. */
typedef enum { KEY_NONE, DIGIT, SUBMIT, CLEAR, CHANGE, LOCK } KeyAction;

void keypad_init(void);
KeyAction keypad_poll(uint8_t enabled, char *digit);

#endif
