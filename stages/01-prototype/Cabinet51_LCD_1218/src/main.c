#include "cabinet.h"
#include <intrins.h>

/* T0 mode 2 auto-reload: 3600 overflows/s, 18 per 5 ms tick.
 * Pulse is atomic. The longest foreground action must stay below
 * 256 overflows (71 ms). No EEPROM programming wait in the ISR. */
static volatile u8 pulse;
static u8 cursor, lcd_last;
static u8 ROM setup_cmd[] = {0x30,0x30,0x30,0x38,0x08,0x01,0x06,0x0C};

void timer0_isr(void) interrupt 1
{
    ++pulse;
}

u8 read_row(u8 drive)
{
    u8 sample;
    MATRIX = drive;
    _nop_(); _nop_(); _nop_(); _nop_(); _nop_();
    sample = (u8)(~MATRIX) & COLS;
    MATRIX = 0xFF;
    _nop_(); _nop_(); _nop_(); _nop_(); _nop_();
    return sample;
}

static void show_lamps(void)
{
    LED0 = (lights & 1) ? LED_ON : LED_OFF;
    LED1 = (lights & 2) ? LED_ON : LED_OFF;
    LED2 = (lights & 4) ? LED_ON : LED_OFF;
    LED3 = (lights & 8) ? LED_ON : LED_OFF;
}

static void lcd_write(u8 rs, u8 v)
{
    LCD_RS = rs != 0;
    LCD_DATA = v;
    _nop_(); _nop_(); _nop_();
    LCD_E = 1;
    _nop_(); _nop_();
    LCD_E = 0;
    _nop_();
    lcd_last = pulse;
}

/* One command or cell per invocation, no LCD clear during operation. */
static void repaint(void)
{
    if (changed) {
        changed = 0;
        cursor = 0;
    }
    if (cursor >= 34 || (u8)(pulse - lcd_last) < 2) return;
    if (cursor == 0) lcd_write(0, 0x80);
    else if (cursor == 17) lcd_write(0, 0xC0);
    else lcd_write(1, screen_char((u8)(cursor - (cursor < 17 ? 1 : 2))));
    ++cursor;
}

void main(void)
{
    u8 last = 0, boot = 0;
    EA = 0;
    LCD_E = 0;
    LCD_RW = 0;
    LCD_RS = 0;
    LCD_DATA = 0xFF;
    EE_SDA = 1;
    EE_SCL = 1;
    MATRIX = 0xFF;
    lights = 0;
    show_lamps();
    TR0 = 0;
    TMOD = (TMOD & 0xF0) | 2;
    TH0 = T0_RELOAD;
    TL0 = T0_RELOAD;
    TF0 = 0;
    ET0 = 1;
    EA = 1;
    TR0 = 1;
    for (;;) {
        if ((u8)(pulse - last) >= IRQ_PER_TICK) {
            last += IRQ_PER_TICK;
            if (boot < 28) {
                ++boot;
                /* First command at 60 ms, then 10 ms apart. */
                if (boot >= 12 && boot < 28 && !(boot & 1))
                    lcd_write(0, setup_cmd[(boot - 12) / 2]);
                if (boot == 28) {
                    app_init();
                    show_lamps();
                    last = pulse;
                }
            } else {
                app_tick(scan_matrix());
                show_lamps();
            }
        }
        if (boot == 28) repaint();
    }
}
