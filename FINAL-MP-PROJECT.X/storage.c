#include <xc.h>
#include "storage.h"
#include "timer.h"

/* Two 10-byte EEPROM slots (addresses 0..9 and 10..19) for power-fail safety:
 * [format, generation, 4-digit PIN, failures, flags, CRC-8, commit] */
enum { FORMAT, GENERATION, PIN_START, FAILURES = PIN_START + PIN_LENGTH,
       FLAGS, CRC, COMMIT, SLOT_SIZE };
#define VALID 0xA5u
#define INVALID 0x00u
#define WRITE_TIMEOUT 3u        /* 40-60 ms max wait per byte (model ~10 ms) */

static uint8_t record[SLOT_SIZE], active_base, generation;
static uint8_t phase, waiting, address, expected;
static uint16_t started;

/* Read one byte from internal PIC16F877A data EEPROM. */
static uint8_t read_byte(uint8_t index)
{
    EEADR = index;
    EECON1bits.EEPGD = 0;
    EECON1bits.RD = 1;
    return EEDATA;
}

/* Trigger a single EEPROM byte write using the required 0x55/0xAA unlock sequence. */
static void start_byte(void)
{
    uint8_t enabled = INTCONbits.GIE;
    EEADR = address;
    EEDATA = expected;
    EECON1bits.EEPGD = 0;
    EECON1bits.WRERR = 0;
    EECON1bits.WREN = 1;

    /* Disable interrupts only across the 5-instruction hardware unlock. */
    do {
        INTCONbits.GIE = 0;
    } while (INTCONbits.GIE);
    EECON2 = 0x55;
    EECON2 = 0xAA;
    EECON1bits.WR = 1;
    if (enabled)
        INTCONbits.GIE = 1;

    EECON1bits.WREN = 0;
}

/* Compute CRC-8 (polynomial 0x07) over the record payload before the commit byte. */
static uint8_t crc8(void)
{
    uint8_t result = 0, i, bit_index;
    for (i = 0; i < CRC; ++i) {
        result ^= record[i];
        for (bit_index = 0; bit_index < 8u; ++bit_index) {
            uint8_t high = result & 0x80u;
            result <<= 1;
            if (high)
                result ^= 0x07u;
        }
    }
    return result;
}

/* Check format, commit marker, CRC-8, value ranges, and emergency invariants. */
static uint8_t valid_record(void)
{
    uint8_t i;
    if (record[COMMIT] != VALID || record[FORMAT] != STORAGE_FORMAT ||
        record[CRC] != crc8() || record[FAILURES] > MAX_FAILURES ||
        record[FLAGS] > 3u || record[FLAGS] == 2u)
        return 0;
    for (i = PIN_START; i < FAILURES; ++i) {
        if (record[i] < FIRST_DIGIT || record[i] > LAST_DIGIT)
            return 0;
        if (record[FLAGS] == 3u &&
            (record[i] != FACTORY_DIGIT || record[FAILURES] != 0u))
            return 0;
    }
    return 1;
}

/* Scan both slots on startup; pick the newest valid record with wrap-safe sequence math. */
LoadResult storage_load(Settings *value)
{
    uint8_t base, i;
    LoadResult result = BLANK;
    active_base = SLOT_SIZE;    /* First commit writes to slot 0 */
    generation = 0;

    for (base = 0; base < 2u * SLOT_SIZE; base += SLOT_SIZE) {
        for (i = 0; i < SLOT_SIZE; ++i) {
            record[i] = read_byte(base + i);
            if (result == BLANK && record[i] != 0xFFu)
                result = CORRUPT;
        }
        if (!valid_record())
            continue;
        if (result == RESTORED) {
            uint8_t distance = (uint8_t)(record[GENERATION] - generation);
            if (distance == 0u || distance == 128u)
                return CORRUPT;
            if (distance > 128u)
                continue;
        }
        active_base = base;
        generation = record[GENERATION];
        for (i = 0; i < PIN_LENGTH; ++i)
            value->pin[i] = (char)record[PIN_START + i];
        value->failures = record[FAILURES];
        value->unlocked = record[FLAGS] & 1u;
        value->emergency = record[FLAGS] >> 1;
        result = RESTORED;
    }
    return result;
}

/* Pack new settings into the staging record for a two-slot atomic commit. */
void storage_begin(const Settings *value)
{
    uint8_t i;
    record[FORMAT] = STORAGE_FORMAT;
    record[GENERATION] = (uint8_t)(generation + 1u);
    for (i = 0; i < PIN_LENGTH; ++i)
        record[PIN_START + i] = (uint8_t)value->pin[i];
    record[FAILURES] = value->failures;
    record[FLAGS] = (uint8_t)(value->unlocked | (value->emergency << 1));
    record[CRC] = crc8();
    record[COMMIT] = VALID;
    phase = 0;
    waiting = 0;
}

/* Step the non-blocking EEPROM writer: invalidate slot, write changed bytes, commit last. */
WriteResult storage_step(uint16_t now)
{
    uint8_t destination = active_base ^ SLOT_SIZE;
    if (EECON1bits.WR) {
        if (!waiting || ELAPSED(now, started) >= WRITE_TIMEOUT)
            return WRITE_FAILED;
        return WRITING;
    }
    if (waiting) {
        waiting = 0;
        if (EECON1bits.WRERR || read_byte(address) != expected)
            return WRITE_FAILED;
        ++phase;
    }
    while (phase <= SLOT_SIZE) {
        if (phase == 0u) {
            address = destination + COMMIT;
            expected = INVALID;
        } else {
            address = (uint8_t)(destination + phase - 1u);
            expected = record[phase - 1u];
        }
        if (read_byte(address) != expected) {
            started = now;
            waiting = 1;
            start_byte();
            return WRITING;
        }
        ++phase;
    }
    active_base = destination;
    generation = record[GENERATION];
    return SAVED;
}
