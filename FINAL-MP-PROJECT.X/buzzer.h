#ifndef SAFELOCK_BUZZER_H
#define SAFELOCK_BUZZER_H

#include <stdint.h>

typedef enum { SILENT, LOCK_SOUND, UNLOCK_SOUND, SAVED_SOUND,
               WRONG_SOUND, EMERGENCY_SOUND } Sound;

void buzzer_init(void);
void buzzer_play(Sound sound, uint16_t now);
void buzzer_update(uint16_t now);

#endif
