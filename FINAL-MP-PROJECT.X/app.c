#include "app.h"
#include "config.h"
#include "keypad.h"
#include "emergency.h"
#include "lcd.h"
#include "buzzer.h"
#include "servo.h"
#include "storage.h"
#include "timer.h"

typedef enum { STARTUP, NORMAL, CHANGE_NEW, CHANGE_CONFIRM, LOCKOUT,
               EMERGENCY_AUTH, MASTER_LOCKOUT, EMERGENCY, STORAGE_ERROR } Mode;
typedef enum { PROMPT, TOO_MANY, SHORT_PIN, DENIED, WRONG, GRANTED,
               LOCKED, MISMATCH, CHANGED } Message;
typedef enum { IDLE, INITIALIZE, AUTHENTICATE, REJECT, RELOCK, CHANGE_PIN,
               RESTORE_ATTEMPTS, ENTER_OVERRIDE, EXIT_OVERRIDE } Operation;

/* Settings holds the persisted state; session auth is RAM-only. */
static Settings settings;
static Mode mode, return_mode;
static Message message;
static Operation operation;
static WriteResult save_status;
static uint8_t authenticated, dirty, override_requested;
static char input[PIN_LENGTH + 1u], candidate[PIN_LENGTH];
static uint8_t length, seconds_left;
static uint16_t mode_since, last_input, message_since;

/* Wipe typed digits and return the screen to the current mode's prompt. */
static void clear_input(void)
{
    length = 0;
    for (uint8_t i = 0; i <= PIN_LENGTH; ++i)
        input[i] = 0;
    message = PROMPT;
    dirty = 1;
}

/* Switch application mode, reset timers, and clear any leftover candidate PIN. */
static void set_mode(Mode next, uint16_t now)
{
    mode = next;
    mode_since = last_input = now;
    clear_input();
    if (next != CHANGE_CONFIRM) {
        for (uint8_t i = 0; i < PIN_LENGTH; ++i)
            candidate[i] = 0;
    }
    if (next == LOCKOUT || next == MASTER_LOCKOUT)
        seconds_left = LOCKOUT_SECONDS;
}

/* Show a temporary message that expires automatically after MESSAGE_TICKS. */
static void feedback(Message next, uint16_t now)
{
    if (next != message)
        dirty = 1;
    message = next;
    message_since = now;
}

/* Render the single owning screen for the current mode and feedback state. */
static void refresh_lcd(void)
{
    dirty = 0;
    switch (mode) {
        case STARTUP: lcd_show("Welcome to", "SafeLock"); return;
        case EMERGENCY: lcd_show("EMERGENCY MODE", "Safe unlocked"); return;
        case STORAGE_ERROR: lcd_show("Storage error", "Use emergency"); return;
        case LOCKOUT:
        case MASTER_LOCKOUT: {
            char line[] = "Left:0 Wait:10s";
            if (seconds_left < 10u) {
                line[12] = (char)('0' + seconds_left);
                line[13] = 's';
                line[14] = 0;
            }
            lcd_show((mode == MASTER_LOCKOUT) ? "Wrong master PIN" : "Incorrect PIN", line);
            return;
        }
        default: break;
    }
    switch (message) {
        case TOO_MANY: lcd_show("Submit or clear", input); break;
        case SHORT_PIN: lcd_show("Invalid password", "Enter 4 digits"); break;
        case DENIED:
            if (settings.unlocked)
                lcd_show("Access denied", "Enter PIN first");
            else
                lcd_show("Access denied", "Unlock first");
            break;
        case WRONG:
            if (settings.failures == 1u)
                lcd_show("Incorrect PIN", "Attempts left: 2");
            else
                lcd_show("Incorrect PIN", "Attempts left: 1");
            break;
        case GRANTED: lcd_show("Access granted", "Safe unlocked"); break;
        case LOCKED: lcd_show("Safe locked", ""); break;
        case MISMATCH: lcd_show("PINs differ", "Try again"); break;
        case CHANGED: lcd_show("Password saved", "Safe unlocked"); break;
        case PROMPT:
            if (mode == EMERGENCY_AUTH)
                lcd_show("Master PIN:", input);
            else if (mode == CHANGE_NEW)
                lcd_show("Enter new PIN:", input);
            else if (mode == CHANGE_CONFIRM)
                lcd_show("Confirm new PIN:", input);
            else if (settings.unlocked && authenticated)
                lcd_show("Safe unlocked", "0 Lock  # Change");
            else if (settings.unlocked && !length)
                lcd_show("Safe unlocked", "Enter PIN");
            else if (settings.unlocked)
                lcd_show("Verify PIN:", input);
            else
                lcd_show("Enter password:", input);
            break;
    }
}

/* Load factory PIN and zero failures; emergency mode also forces unlocked. */
static void factory_settings(uint8_t emergency)
{
    for (uint8_t i = 0; i < PIN_LENGTH; ++i)
        settings.pin[i] = FACTORY_DIGIT;
    settings.failures = 0;
    settings.emergency = emergency;
    settings.unlocked = emergency;
}

/* Start a non-blocking EEPROM save (macro saves one hardware stack level). */
#define begin_save(next) do { \
    operation = (next); \
    save_status = WRITING; \
    storage_begin(&settings); \
} while (0)

/* Restore saved state from EEPROM on power-up and recover servo target. */
void app_init(void)
{
    LoadResult loaded = storage_load(&settings);
    uint16_t now = timer_now();
    authenticated = 0;
    return_mode = NORMAL;
    operation = IDLE;
    override_requested = 0;
    emergency_recover(loaded == RESTORED && settings.emergency);
    if (loaded == CORRUPT) {
        set_mode(STORAGE_ERROR, now);
    } else if (loaded == BLANK) {
        factory_settings(0);
        begin_save(INITIALIZE);
    } else {
        servo_set_target(settings.unlocked);
        if (settings.emergency)
            set_mode(EMERGENCY, now);
        else if (settings.failures == MAX_FAILURES)
            set_mode(LOCKOUT, now);
        else
            set_mode(STARTUP, now);
    }
}

/* Apply servo motion, screen changes, and buzzer only after EEPROM commit succeeds. */
static void finish_save(Operation completed, uint16_t now)
{
    switch (completed) {
        case INITIALIZE:
            servo_set_target(0);
            set_mode(STARTUP, now);
            break;
        case AUTHENTICATE:
            servo_set_target(1);
            authenticated = 1;
            set_mode(NORMAL, now);
            feedback(GRANTED, now);
            buzzer_play(UNLOCK_SOUND, now);
            break;
        case REJECT:
            if (settings.failures == MAX_FAILURES)
                set_mode(LOCKOUT, now);
            else {
                set_mode(NORMAL, now);
                feedback(WRONG, now);
            }
            buzzer_play(WRONG_SOUND, now);
            break;
        case RELOCK:
            servo_set_target(0);
            authenticated = 0;
            set_mode(NORMAL, now);
            feedback(LOCKED, now);
            buzzer_play(LOCK_SOUND, now);
            break;
        case CHANGE_PIN:
            set_mode(NORMAL, now);
            feedback(CHANGED, now);
            buzzer_play(SAVED_SOUND, now);
            break;
        case RESTORE_ATTEMPTS:
            set_mode(NORMAL, now);
            break;
        case ENTER_OVERRIDE:
        case EXIT_OVERRIDE:
            servo_set_target(1);
            set_mode(settings.emergency ? EMERGENCY : STARTUP, now);
            buzzer_play(EMERGENCY_SOUND, now);
            break;
        case IDLE: break;
    }
}

/* Compare the 4-digit input buffer against a stored or candidate PIN. */
static uint8_t matches(const char *pin)
{
    for (uint8_t i = 0; i < PIN_LENGTH; ++i) {
        if (input[i] != pin[i])
            return 0;
    }
    return 1;
}

/* Handle SUBMIT (9 / A): return immediate result only if EEPROM needs no write. */
static Operation submit(uint16_t now)
{
    if (length != PIN_LENGTH) {
        feedback(SHORT_PIN, now);
    } else if (mode == EMERGENCY_AUTH) {
        if (matches(MASTER_PIN)) {
            authenticated = 0;
            factory_settings(1);
            begin_save(ENTER_OVERRIDE);
        } else {
            set_mode(MASTER_LOCKOUT, now);
            buzzer_play(WRONG_SOUND, now);
        }
    } else if (mode == CHANGE_NEW) {
        for (uint8_t i = 0; i < PIN_LENGTH; ++i)
            candidate[i] = input[i];
        set_mode(CHANGE_CONFIRM, now);
    } else if (mode == CHANGE_CONFIRM) {
        if (!matches(candidate)) {
            set_mode(CHANGE_NEW, now);
            feedback(MISMATCH, now);
        } else {
            if (matches(settings.pin))
                return CHANGE_PIN;
            for (uint8_t i = 0; i < PIN_LENGTH; ++i)
                settings.pin[i] = candidate[i];
            begin_save(CHANGE_PIN);
        }
    } else if (matches(settings.pin)) {
        if (settings.unlocked && !settings.failures)
            return AUTHENTICATE;
        settings.unlocked = 1;
        settings.failures = 0;
        begin_save(AUTHENTICATE);
    } else {
        ++settings.failures;
        begin_save(REJECT);
    }
    return IDLE;
}

/* Handle digits, CLEAR, CHANGE, and LOCK for the active mode. */
static void handle_key(KeyAction key, char digit, uint16_t now)
{
    if (mode == NORMAL && authenticated) {
        if (key == CHANGE)
            set_mode(CHANGE_NEW, now);
        else if (key == LOCK) {
            settings.unlocked = 0;
            begin_save(RELOCK);
        }
    } else if (key == DIGIT) {
        if (length == PIN_LENGTH)
            feedback(TOO_MANY, now);
        else {
            input[length++] = digit;
            last_input = now;
            message = PROMPT;
            dirty = 1;
        }
    } else if (key == CLEAR) {
        if (length)
            last_input = now;
        if (length || message != PROMPT)
            clear_input();
    } else if (mode == NORMAL && key == CHANGE) {
        feedback(DENIED, now);
    }
}

/* Run welcome, lockout 1 s countdown, 20 s inactivity, and message expiry timers. */
static void update_timeouts(uint16_t now)
{
    if (mode == STARTUP) {
        if (ELAPSED(now, mode_since) >= WELCOME_TICKS)
            set_mode(NORMAL, now);
    } else if (mode == LOCKOUT || mode == MASTER_LOCKOUT) {
        if (ELAPSED(now, mode_since) >= TICKS_PER_SECOND) {
            mode_since += TICKS_PER_SECOND;
            --seconds_left;
            dirty = 1;
            if (!seconds_left) {
                if (mode == MASTER_LOCKOUT) {
                    set_mode(return_mode, now);
                } else {
                    /* LCD displays 0s briefly while EEPROM restores 3 attempts. */
                    settings.failures = 0;
                    begin_save(RESTORE_ATTEMPTS);
                }
            }
        }
    } else if ((length || mode == CHANGE_NEW || mode == CHANGE_CONFIRM ||
                mode == EMERGENCY_AUTH) &&
               ELAPSED(now, last_input) >= INPUT_TICKS) {
        set_mode((mode == EMERGENCY_AUTH) ? return_mode : NORMAL, now);        /* Keep session and target unchanged */
    } else if (message != PROMPT && ELAPSED(now, message_since) >= MESSAGE_TICKS) {
        message = PROMPT;
        dirty = 1;
    }
}

/* Main non-blocking tick: emergency first, then EEPROM, timers, keypad, and LCD. */
void app_update(uint16_t now)
{
    Operation completed = IDLE;
    char digit = 0;
    KeyAction key;

    if (emergency_poll(now) && mode != MASTER_LOCKOUT) {
        override_requested = 1;
        buzzer_play(SILENT, now);
    }

    key = keypad_poll(operation == IDLE && !override_requested &&
                      !emergency_pending() && (mode == NORMAL ||
                      mode == CHANGE_NEW || mode == CHANGE_CONFIRM ||
                      mode == EMERGENCY_AUTH), &digit);

    /* Finish any in-flight EEPROM write before starting a new save or override. */
    if (operation != IDLE) {
        if (save_status == WRITING)
            save_status = storage_step(now);
        if (save_status == WRITING || emergency_pending())
            return;
        if (save_status == WRITE_FAILED) {
            authenticated = 0;
            set_mode(STORAGE_ERROR, now);
        } else {
            completed = operation;
        }
    }
    if (override_requested) {
        uint8_t exiting = (mode == EMERGENCY);
        if (completed == ENTER_OVERRIDE || completed == EXIT_OVERRIDE)
            exiting = settings.emergency;
        override_requested = 0;
        if (exiting) {
            operation = IDLE;
            authenticated = 0;
            clear_input();
            for (uint8_t i = 0; i < PIN_LENGTH; ++i)
                candidate[i] = 0;
            settings.emergency = 0;
            begin_save(EXIT_OVERRIDE);
        } else {
            operation = IDLE;
            if (completed != IDLE)
                finish_save(completed, now);
            if (mode == EMERGENCY_AUTH) {
                set_mode(return_mode, now);
            } else {
                return_mode = (mode == STORAGE_ERROR || mode == LOCKOUT) ? mode : NORMAL;
                set_mode(EMERGENCY_AUTH, now);
                buzzer_play(SILENT, now);
            }
        }
        return;
    }
    if (emergency_pending())
        return;
    // Keep operation intact across both interrupt checks so a bounce never drops it.
    operation = IDLE;
    if (completed != IDLE)
        finish_save(completed, now);

    Mode before_timeout = mode;
    update_timeouts(now);
    if (mode == before_timeout && operation == IDLE) {
        if (key != KEY_NONE && !emergency_pending()) {
            if (key == SUBMIT) {
                if (mode != NORMAL || !authenticated) {
                    completed = submit(now);
                    if (completed != IDLE)
                        finish_save(completed, now);
                }
            } else {
                handle_key(key, digit, now);
            }
        }
    }
    if (dirty && !emergency_pending())
        refresh_lcd();
}
