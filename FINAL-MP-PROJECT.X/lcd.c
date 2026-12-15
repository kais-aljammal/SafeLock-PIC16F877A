#include <xc.h>
#include "config.h"
#include "lcd.h"

#define LCD_RS 0x01u            /* RC0 */
#define LCD_ENABLE 0x08u        /* RC3 */
#define LCD_COLUMNS 16u

/* Shadow copy of the 16x2 screen so we only send characters that changed. */
static unsigned char displayed[2][LCD_COLUMNS];

/* Send one command or character byte over 8-bit PORTD (RW is grounded). */
static void write_byte(unsigned char value, unsigned char rs)
{
    /* Whole-port PORTC writes avoid RMW glitches on RC1 (servo) and RC2 (buzzer). */
    PORTC = rs;
    PORTD = value;
    __delay_us(1);
    PORTC = rs | LCD_ENABLE;
    __delay_us(2);
    PORTC = rs;
    __delay_us(50);
}

/* Run HD44780 8-bit 2-line startup sequence and clear display cache. */
void lcd_init(void)
{
    PORTD = 0;
    TRISD = 0;
    __delay_ms(40);
    write_byte(0x38, 0);
    __delay_ms(5);
    write_byte(0x38, 0);
    __delay_us(150);
    write_byte(0x38, 0);
    write_byte(0x0C, 0);        /* Display ON, cursor OFF */
    write_byte(0x06, 0);        /* Auto-increment cursor */
    write_byte(0x01, 0);        /* Clear display */
    __delay_ms(2);
    for (unsigned char row = 0; row < 2u; ++row)
        for (unsigned char col = 0; col < LCD_COLUMNS; ++col)
            displayed[row][col] = ' ';
}

/* Update both 16-char rows in place (inlined row loop saves one hardware stack level). */
void lcd_show(const char *top, const char *bottom)
{
    for (unsigned char row = 0; row < 2u; ++row) {
        const char *text = row ? bottom : top;
        unsigned char address = row ? 0xC0u : 0x80u;
        unsigned char needs_address = 1u;

        for (unsigned char col = 0; col < LCD_COLUMNS; ++col) {
            unsigned char c = *text ? (unsigned char)*text++ : ' ';
            if (c == displayed[row][col]) {
                needs_address = 1u;
            } else {
                if (needs_address)
                    write_byte((unsigned char)(address + col), 0);
                write_byte(c, LCD_RS);
                displayed[row][col] = c;
                needs_address = 0u;
            }
        }
    }
}
