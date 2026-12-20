#include "board.h"
#include "locker.h"
#include <intrins.h>

static volatile u8 tick;
static u8 divided;
static const u8 code init_cmd[]={0x30,0x30,0x30,0x38,0x08,0x01,0x06,0x0C};
static u8 init_step,cursor;

void timer0_isr(void) interrupt 1 using 1
{
    if (++divided==TICK_DIV) {divided=0; ++tick;}
}

static void write_lcd(u8 rs,u8 v)
{
    u8 n;
    LCD_RS=rs;
    LCD_BUS=v;
    _nop_(); _nop_(); _nop_(); _nop_();
    LCD_E=1;
    _nop_(); _nop_();
    LCD_E=0;
    for (n=0;n<18;++n) {_nop_(); _nop_(); _nop_();}
}

/* Start after 50 ms. Commands separated by 5 ms, including clear.
 * Write four cells per tick, with explicit addresses at both row starts. */
static void service(void)
{
    u8 i;
    if (init_step<18) {
        if (init_step>=10) write_lcd(0,init_cmd[init_step-10]);
        ++init_step;
        return;
    }
    if (locker_step(poll_key())) cursor=0;
    LED0=lamp_on() ? 0 : 1;
    if (cursor==32) return;
    if (cursor==0) write_lcd(0,0x80);
    if (cursor==16) write_lcd(0,0xC0);
    for (i=0;i<4;++i) {
        write_lcd(1,locker_cell(cursor));
        ++cursor;
    }
}

void main(void)
{
    u8 last=0;
    EA=0;
    LCD_E=0;
    LCD_RW=0;
    LCD_RS=0;
    LCD_BUS=0xFF;
    KEYS=RELEASE_ALL;
    LED0=1;
    locker_init();
    TMOD=0x02;
    TH0=TL0=0;
    TF0=0;
    ET0=1;
    TR0=1;
    EA=1;
    for (;;) {
        if (last!=tick) {++last; service();}
    }
}
