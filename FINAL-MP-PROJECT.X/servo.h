#ifndef SAFELOCK_SERVO_H
#define SAFELOCK_SERVO_H

#include <stdint.h>

void servo_init(void);
void servo_set_target(uint8_t unlocked);
void servo_compare_isr(void);

#endif
