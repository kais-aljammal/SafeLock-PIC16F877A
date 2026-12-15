#ifndef SAFELOCK_CONFIG_H
#define SAFELOCK_CONFIG_H

/* Set to 1 for Proteus 4x3 simulation, 0 later for physical 4x4 hardware. */
#define SAFELOCK_PROFILE_PROTEUS 1

#define _XTAL_FREQ 4000000UL    /* 4 MHz external crystal */
#define PIN_LENGTH 4u           /* Fixed 4-digit PIN */
#define MAX_FAILURES 3u         /* Wrong tries before lockout */
#define MASTER_PIN "7777"       /* Fixed factory master PIN (never changeable) */

/* Active keypad, servo, and EEPROM profile settings. */
#if SAFELOCK_PROFILE_PROTEUS
#define FACTORY_DIGIT '1'       /* Default PIN: 1111 */
#define FIRST_DIGIT '1'
#define LAST_DIGIT '8'
#define KEYPAD_COLUMNS 3u       /* RA0..RA2 */
#define KEYPAD_COL_MASK 0x07u   /* Idle high on RA0..RA2 */
#define KEYPAD_COL_TRIS 0x38u   /* RA0..RA2 outputs, RA3..RA5 inputs */
#define KEYPAD_SCAN_COUNTS 15u  /* 15 * 256 us = 3.84 ms between scans */
#define KEYPAD_STABLE_SAMPLES 2u /* ~7.7 ms debounce for Proteus clicks */
#define SERVO_LOCK_US 1000u     /* -90 deg locked */
#define SERVO_OPEN_US 1501u     /* 0.00 deg unlocked in Proteus */
#define STORAGE_FORMAT 0x31u    /* EEPROM record version for 4x3 profile */
#else
#define FACTORY_DIGIT '0'       /* Default PIN: 0000 */
#define FIRST_DIGIT '0'
#define LAST_DIGIT '9'
#define KEYPAD_COLUMNS 4u       /* RA0..RA3 */
#define KEYPAD_COL_MASK 0x0Fu   /* Idle high on RA0..RA3 */
#define KEYPAD_COL_TRIS 0x30u   /* RA0..RA3 outputs, RA4..RA5 inputs */
#define KEYPAD_SCAN_COUNTS 20u  /* 20 * 256 us = 5.12 ms between scans */
#define KEYPAD_STABLE_SAMPLES 3u /* ~15 ms debounce for real switches */
#define SERVO_LOCK_US 1000u     /* Recalibrate on physical servo */
#define SERVO_OPEN_US 1500u     /* Recalibrate on physical servo */
#define STORAGE_FORMAT 0x32u    /* EEPROM record version for 4x4 profile */
#endif

/* Software tick runs once per 20 ms servo frame (50 Hz). */
#define TICKS_PER_SECOND 50u
#define WELCOME_TICKS (2u * TICKS_PER_SECOND)   /* 2 s startup screen */
#define INPUT_TICKS (20u * TICKS_PER_SECOND)    /* 20 s idle input timeout */
#define LOCKOUT_SECONDS 10u                     /* 10 s lockout countdown */
#define MESSAGE_TICKS 75u                       /* 1.5 s temporary feedback */
#define DEBOUNCE_TICKS 2u                       /* 40 ms emergency debounce */

#endif
