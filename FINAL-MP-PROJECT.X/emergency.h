#ifndef SAFELOCK_EMERGENCY_H
#define SAFELOCK_EMERGENCY_H

#include <stdint.h>

void emergency_init(void);
void emergency_isr(void);
void emergency_recover(uint8_t already_active);
uint8_t emergency_poll(uint16_t now);
uint8_t emergency_pending(void);

#endif
