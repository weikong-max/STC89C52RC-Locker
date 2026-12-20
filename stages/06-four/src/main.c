#include "locker.h"
#include <intrins.h>

static volatile u8 clock_ticks;
static u8 prescale;
static u8 ROM drive[4]={ROW1_MASK,ROW2_MASK,ROW3_MASK,ROW4_MASK};

/* 11.0592 MHz / 12 / 256 / 18 = 200 Hz.
 * Hardware reload prevents ISR entry latency accumulating over 180 s. */
void timer0_isr(void) interrupt 1 using 1
{
    if (--prescale==0) {
        prescale=OVERFLOWS;
        ++clock_ticks;
    }
}

static u8 scan(void)
{
    u8 i;
    for (i=0; i<4; ++i) {
        KEY_PORT=(u8)~drive[i];
        _nop_(); _nop_(); _nop_(); _nop_(); _nop_();
        _nop_(); _nop_(); _nop_();
        rows[i]=(u8)(~KEY_PORT & COL_MASK);
        KEY_PORT=0xff;
    }
    return decode_matrix();
}

static void set_lamps(u8 lit)
{
    LAMP1=(lit&1) ? LED_ON_LEVEL : LED_OFF_LEVEL;
    LAMP2=(lit&2) ? LED_ON_LEVEL : LED_OFF_LEVEL;
    LAMP3=(lit&4) ? LED_ON_LEVEL : LED_OFF_LEVEL;
    LAMP4=(lit&8) ? LED_ON_LEVEL : LED_OFF_LEVEL;
}

static void lcd_byte(u8 rs,u8 value)
{
    u8 i;
    LCD_RS=rs;
    LCD_BUS=value;
    _nop_(); _nop_(); _nop_(); _nop_();
    LCD_EN=1;
    _nop_(); _nop_();
    LCD_EN=0;
    /* A short per-byte guard, >= 56 us on the 12T target.
     * Slow commands are separated by whole scheduler ticks. */
    for (i=0; i<18; ++i) { _nop_(); _nop_(); _nop_(); }
}

static u8 ROM setup_bytes[]={0x30,0x30,0x30,0x38,0x08,0x01,0x06,0x0c};
static u8 init_step, cursor;
static void lcd_service(void)
{
    u8 i;
    if (init_step<10) { ++init_step; return; }
    if (init_step<18) {
        lcd_byte(0,setup_bytes[init_step-10]);
        ++init_step;
        return;
    }
    if (dirty) { dirty=0; cursor=0; }
    if (cursor>=32) return;
    if (!cursor) lcd_byte(0,0x80);
    if (cursor==16) lcd_byte(0,0xc0);
    for (i=0; i<4; ++i) {
        lcd_byte(1,screen_char(cursor));
        ++cursor;
    }
}
void main(void)
{
    u8 last,raw;
    EA=0;
    LCD_EN=0;
    LCD_RW=0;
    LCD_RS=0;
    LCD_BUS=0xff;
    I2C_SDA=1;
    I2C_SCL=1;
    KEY_PORT=0xff;
    set_lamps(0);
    locker_init();
    cursor=32;
    init_step=0;
    clock_ticks=last=0;
    prescale=OVERFLOWS;
    TMOD=0x02;
    TH0=TL0=T0_RELOAD;
    TF0=0;
    ET0=1;
    TR0=1;
    EA=1;
    for (;;) {
        if (last!=clock_ticks) {
            ++last;
            raw=BLOCKED;
            if (mode!=FROZEN && mode!=FAULT && init_step>=18) raw=scan();
            locker_tick(raw);
            set_lamps(lamps());
            lcd_service();
        }
    }
}
