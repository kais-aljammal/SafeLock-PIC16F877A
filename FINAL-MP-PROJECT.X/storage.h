#ifndef SAFELOCK_STORAGE_H
#define SAFELOCK_STORAGE_H

#include "config.h"
#include <stdint.h>

typedef struct {
    char pin[PIN_LENGTH];
    uint8_t failures;
    uint8_t unlocked;
    uint8_t emergency;
} Settings;

typedef enum { BLANK, RESTORED, CORRUPT } LoadResult;
typedef enum { WRITING, SAVED, WRITE_FAILED } WriteResult;

LoadResult storage_load(Settings *value);
void storage_begin(const Settings *value);
WriteResult storage_step(uint16_t now);

#endif
