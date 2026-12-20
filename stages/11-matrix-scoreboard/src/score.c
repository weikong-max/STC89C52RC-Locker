#include "board.h"
#include "seg8.h"

u8 points[SEG8_WIDTH];
/* Eight snapshots, four packed BCD bytes each. Both sides restored together. */
#define DEPTH 8u
static u8 history[DEPTH][4];
static u8 next_slot,used,held,candidate,stable;

static void zero_scores(void)
{
    u8 i;
    for (i=0;i<8;++i) points[i]=0;
}

void score_reset(void)
{
    next_slot=used=candidate=stable=0;
    held=1;
    zero_scores();
}

static void save(void)
{
    u8 i;
    for (i=0;i<4;++i)
        history[next_slot][i]=(u8)((points[2*i]<<4)|points[2*i+1]);
    next_slot=(next_slot+1u)&(DEPTH-1u);
    if (used<DEPTH) ++used;
}

static u8 apply(u8 key)
{
    u8 i,start,pair;
    if (key==UNDO) {
        if (!used) return 0;
        --used;
        next_slot=(next_slot+DEPTH-1u)&(DEPTH-1u);
        for (i=0;i<4;++i) {
            pair=history[next_slot][i];
            points[2*i]=pair>>4;
            points[2*i+1]=pair&15u;
        }
    } else if (key==CLEAR) {
        for (i=0;i<8;++i) if (points[i]) break;
        if (i==8) return 0;
        save();
        zero_scores();
    } else {
        if (key!=LEFT_UP && key!=RIGHT_UP) return 0;
        start=(key==LEFT_UP)?0:4;
        i=start+3;
        while (points[i]==9) {
            if (i==start) return 0;
            --i;
        }
        save();
        ++points[i];
        while (++i<start+4) points[i]=0;
    }
    return 1;
}

/* One call per 450 Hz display frame. Wait for a full release after a chord. */
u8 score_sample(u8 key)
{
    if (key==BLOCKED) {
        held=1;
        stable=0;
    } else if (held) {
        if (key) stable=0;
        else if (++stable>=STABLE_TICKS) { held=0; stable=0; }
    } else if (!key) stable=0;
    else {
        if (candidate!=key) { candidate=key; stable=0; }
        if (++stable>=STABLE_TICKS) {
            held=1;
            stable=0;
            return apply(key);
        }
    }
    return 0;
}
