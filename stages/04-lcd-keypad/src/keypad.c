#include "board.h"
#include "keypad.h"
#include <intrins.h>

#define CHORD 0xFEu
#define STABLE 5u
static const u8 code rows[4]=ROW_LEVELS;
static u8 held, candidate, samples;

/* Scan the complete matrix. Any ambiguous combination is suppressed. */
static u8 scan(void)
{
    u8 r,c,bits,hit=NO_EVENT;
    for (r=0;r<4;++r) {
        KEYS=rows[r];
        _nop_(); _nop_(); _nop_(); _nop_(); _nop_(); _nop_(); _nop_(); _nop_();
        bits=(u8)(~KEYS & COLS);
        KEYS=RELEASE_ALL;
        if (!bits) continue;
        if (hit!=NO_EVENT || (bits & (bits-1u))) return CHORD;
        c=0;
        while (!(bits & 1u)) {++c; bits>>=1;}
        hit=r*4u+c;
    }
    return hit;
}

/* 5 equal samples spaced 5 ms apart. Require stable all-up to rearm. */
u8 poll_key(void)
{
    u8 k=scan();
    if (k==CHORD) {held=1; samples=0; return NO_EVENT;}
    if (held) {
        if (k!=NO_EVENT) samples=0;
        else if (++samples>=STABLE) {held=0; samples=0;}
    } else if (k==NO_EVENT) samples=0;
    else {
        if (candidate!=k) {candidate=k; samples=0;}
        if (++samples>=STABLE) {held=1; samples=0; return k;}
    }
    return NO_EVENT;
}
