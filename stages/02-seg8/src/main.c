#include "board.h"
#include "seg8.h"

/* Stand-alone automatic display test. No key, LCD, I2C or UART driver. */
static const u8 code numerals[10]={
    0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F
};
static u8 data picture[SEG8_WIDTH];

/* One cycle: 4 s label, 4 s digit sweep, 4 s segment sweep,
 * 5 s numerals, 0.5 s blank. Advance once per accepted picture. */
static void prepare(u8 step)
{
    u8 i,mask;
    if (step==0) {
        for (i=0;i<8;++i) picture[i]=numerals[i+1];
    } else if (step<=8) {
        for (i=0;i<8;++i)
            picture[i]=(i+1==step) ? (numerals[8] | SEG8_DP) : OFF_CODE;
    } else {
        if (step<=16) mask=(u8)(1u<<(step-9));
        else if (step<=26) mask=numerals[step-17];
        else mask=OFF_CODE;
        for (i=0;i<8;++i) picture[i]=mask;
    }
}

void main(void)
{
    u8 step;
    u16 duration;
    seg8_init();
    step=0;
    prepare(step);
    duration=4u*FRAME_HZ;
    for (;;) {
        if (seg8_queue(picture,duration)) {
            if (++step==28) step=0;
            prepare(step);
            duration=step ? FRAME_HZ/2u : 4u*FRAME_HZ;
        }
    }
}
