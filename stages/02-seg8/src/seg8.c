#include "board.h"
#include "seg8.h"
#include <intrins.h>

static const u8 code select_lut[SEG8_WIDTH]=SELECT_TABLE;
static volatile u8 data banks[2][SEG8_WIDTH];
static volatile u8 front, pending;
static volatile u16 queued_frames;
static u16 frames_left;
static u8 position;

void seg8_init(void)
{
    EA=0;
    TR0=0;
    SEG_BUS=OFF_CODE;
    SELECT_PORT=SELECT_FIXED;
    front=pending=position=0;
    frames_left=0;
    TMOD=(TMOD & 0xF0u) | 0x02u; /* Timer 0 auto reload, internal clock */
    TH0=T0_RELOAD;
    TL0=T0_RELOAD;
    TF0=0;
    ET0=1;
    TR0=1;
    EA=1;
}

u8 seg8_queue(const u8 data *masks, u16 frames)
{
    u8 i, back;
    if (pending || !frames) return 0;
    /* The ISR only switches banks while pending is set. */
    back=front ^ 1u;
    for (i=0;i<SEG8_WIDTH;++i) banks[back][i]=masks[i];
    queued_frames=frames;
    pending=1;
    return 1;
}

void timer0_isr(void) interrupt 1 using 1
{
    /* Blank the old digit, change the decoder, wait, then drive segments. */
    SEG_BUS=OFF_CODE;
    _nop_();
    _nop_();
    SELECT_PORT=select_lut[position];
    _nop_();
    _nop_();
    if (position==0 && !frames_left && pending) {
        front^=1u;
        frames_left=queued_frames;
        pending=0;
    }
    if (frames_left) SEG_BUS=banks[front][position];
    if (++position==SEG8_WIDTH) {
        position=0;
        if (frames_left) --frames_left;
    }
}
