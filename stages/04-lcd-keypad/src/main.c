#include "board.h"
#include "keypad.h"
#include <intrins.h>

static volatile u8 tick;
static u8 divided;
static const u8 code init_cmd[]={0x30,0x30,0x30,0x38,0x08,0x01,0x06,0x0C};
static const char code welcome[2][17]={"KEY TEST        ","PRESS A KEY     "};
static const char code label[16][9]={
    "0       ","1       ","2       ","3       ",
    "4       ","5       ","6       ","7       ",
    "8       ","9       ","STORE   ","TAKE    ",
    "OK      ","UNUSED 1","UNUSED 2","UNUSED 3"
};
static const char code prefix[]="COUNT ";
static u8 init_step,cursor,shown;
static u8 digits[5];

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

static void accept(u8 k)
{
    u8 i;
    shown=k;
    cursor=0;
    if (k>=13) return;
    /* Saturating five-digit volatile count. */
    i=5;
    while (i && digits[i-1]==9) --i;
    if (!i) return;
    ++digits[i-1];
    while (i<5) digits[i++]=0;
}

static u8 cell(u8 p)
{
    if (shown==NO_EVENT) return welcome[p>>4][p&15];
    if (p<8) return label[shown][p];
    if (p>=16 && p<22) return prefix[p-16];
    if (p>=22 && p<27) return '0'+digits[p-22];
    return ' ';
}

/* Start after 50 ms. Commands separated by 5 ms, including clear.
 * Write four cells per tick, with explicit addresses at both row starts. */
static void service(void)
{
    u8 i,k;
    if (init_step<18) {
        if (init_step>=10) write_lcd(0,init_cmd[init_step-10]);
        ++init_step;
        return;
    }
    if (shown!=NO_EVENT || cursor==32) {
        k=poll_key();
        if (k!=NO_EVENT) accept(k);
    }
    if (cursor==32) return;
    if (cursor==0) write_lcd(0,0x80);
    if (cursor==16) write_lcd(0,0xC0);
    for (i=0;i<4;++i) {
        write_lcd(1,cell(cursor));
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
    shown=NO_EVENT;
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
