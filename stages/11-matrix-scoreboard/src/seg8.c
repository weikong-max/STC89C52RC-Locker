#include "board.h"
#include "seg8.h"
#include <intrins.h>

/* Derived from the verified Seg8_Diag scan. Hold each image until replaced. */
static const u8 code select_lut[SEG8_WIDTH]=SELECT_TABLE;
static const u8 code numerals[]={63,6,91,79,102,109,125,7,127,111};
static volatile u8 data banks[2][SEG8_WIDTH];
static volatile u8 front, pending;
static u8 position;
volatile u8 frame;

void seg8_init(void)
{
    EA=0;
    TR0=0;
    SEG_BUS=OFF_CODE;
    SELECT_PORT=SELECT_FIXED;
    frame=front=pending=position=0;
    TMOD=(TMOD & 0xF0u) | 0x02u;
    TH0=T0_RELOAD;
    TL0=T0_RELOAD;
    TF0=0;
    ET0=1;
    TR0=1;
    EA=1;
}

u8 seg8_publish(void)
{
    u8 i,back;
    if (pending) return 0;
    back=front^1u;
    for (i=0;i<SEG8_WIDTH;++i) banks[back][i]=numerals[points[i]];
    pending=1;
    return 1;
}

void timer0_isr(void) interrupt 1 using 1
{
    SEG_BUS=OFF_CODE;
    _nop_();
    _nop_();
    SELECT_PORT=select_lut[position];
    _nop_();
    _nop_();
    if (!position && pending) {
        front^=1u;
        pending=0;
    }
    SEG_BUS=banks[front][position];
    if (++position==SEG8_WIDTH) {
        position=0;
        ++frame;
    }
}
