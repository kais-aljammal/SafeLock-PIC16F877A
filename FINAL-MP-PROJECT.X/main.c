#include <xc.h>
#include "config.h"
#include "app.h"
#include "servo.h"
#include "buzzer.h"
#include "keypad.h"
#include "emergency.h"
#include "lcd.h"
#include "timer.h"

/* PIC16F877A config: 4 MHz XT crystal, WDT off, power-up & brown-out reset on, LVP off. */
#pragma config FOSC = XT, WDTE = OFF, PWRTE = ON, BOREN = ON
#pragma config LVP = OFF, CPD = OFF, WRT = OFF, CP = OFF

/* Single hardware interrupt vector shared by Timer1/CCP2 (servo) and RB0 (emergency). */
void __interrupt() interrupt_handler(void)
{
    if (INTCONbits.PEIE && PIE2bits.CCP2IE && PIR2bits.CCP2IF) {
        PIR2bits.CCP2IF = 0;
        servo_compare_isr();
    }
    if (INTCONbits.INTE && INTCONbits.INTF) {
        INTCONbits.INTF = 0;
        emergency_isr();
    }
}

/* Initialize digital GPIO, peripheral drivers, interrupts, and application state. */
void main(void)
{
    INTCON = 0;
    PIE1 = 0;
    PIE2 = 0;
    ADCON0 = 0;                 /* ADC off */
    ADCON1 = 0x06;              /* All PORTA/PORTE pins set to digital */
    CMCON = 0x07;               /* Analog comparators off */

    PORTA = 0;
    PORTB = 0;
    PORTC = 0;
    PORTD = 0;
    PORTE = 0;
    TRISC = 0x00;               /* RC0/3 LCD, RC1 servo, RC2 buzzer, RC4..7 unused LOW */
    TRISE = 0x00;               /* PSP off (PSPMODE=0) and unused RE0..2 driven LOW */

    keypad_init();
    buzzer_init();
    emergency_init();
    servo_init();

    INTCONbits.PEIE = 1;
    INTCONbits.GIE = 1;

    lcd_init();
    app_init();

    /* Non-blocking main loop driven by the 20 ms servo frame tick. */
    for (;;) {
        uint16_t now = timer_now();
        app_update(now);
        buzzer_update(now);
    }
}
