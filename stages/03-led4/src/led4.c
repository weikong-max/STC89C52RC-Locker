#include "board.h"
#include "led4.h"

static const unsigned char code masks[4] = {LEFT_1, LEFT_2, LEFT_3, LEFT_4};
static unsigned char slot, frames, tenths, seconds, pattern;

void led4_start(void)
{
    EA = 0;
    TR0 = 0;
    SEGMENTS = 0;
    LED_PORT = ALL_OFF;
    slot = frames = tenths = seconds = 0;
    pattern = LEFT_1;
    TMOD = (TMOD & 0xF0u) | 0x02u;
    TH0 = TL0 = T0_RELOAD;
    TF0 = 0;
    ET0 = 1;
    TR0 = 1;
    EA = 1;
}

/* Only one sink active per slot, including apparent group flashes.
 * 4 slots/frame, 90 frames/100 ms. Patterns change at frame boundaries. */
void timer0_isr(void) interrupt 1 using 1
{
    LED_PORT = ALL_OFF ^ (pattern & masks[slot]);
    if (++slot < 4) return;
    slot = 0;
    if (++frames < FRAMES_PER_TENTH) return;
    frames = 0;
    if (++tenths == 10) {
        tenths = 0;
        if (++seconds == 10) seconds = 0;
    }
    if (seconds < 4) pattern = masks[seconds];
    else if (seconds == 5) pattern = (tenths & 1u) ? 0 : 0xF0u;
    else if (seconds >= 6 && seconds < 9 && tenths < 5) pattern = 0xF0u;
    else pattern = 0;
}
