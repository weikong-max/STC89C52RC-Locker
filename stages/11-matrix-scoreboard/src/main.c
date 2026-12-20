#include "board.h"
#include "seg8.h"
#include <intrins.h>

static const u8 code row_level[4]=ROW_LEVELS;

/* Read all rows so that a second key cannot turn into a clear/undo. */
static u8 scan(void)
{
    u8 i,cols,key;
    key=0;
    for (i=0;i<4;++i) {
        KEY_PORT=row_level[i];
        _nop_(); _nop_(); _nop_(); _nop_();
        _nop_(); _nop_(); _nop_(); _nop_();
        cols=(u8)(~KEY_PORT & COL_MASK);
        KEY_PORT=RELEASE_ALL;
        if (cols) {
            if (i || (cols & (cols-1u))) key=BLOCKED;
            else key=cols;
        }
    }
    return key;
}

void main(void)
{
    u8 last,tick,dirty;
    KEY_PORT=RELEASE_ALL;
    score_reset();
    dirty=1;
    last=0;
    seg8_init();
    for (;;) {
        tick=frame;
        if (last!=tick) {
            last=tick;
            if (score_sample(scan())) dirty=1;
        }
        if (dirty && seg8_publish()) dirty=0;
    }
}
