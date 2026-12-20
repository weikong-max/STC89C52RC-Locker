#include "cabinet.h"

static u8 ROM rows[4] = {ROW1, ROW2, ROW3, ROW4};
static u8 ROM cols[4] = {COL1, COL2, COL3, COL4};
u8 scan_matrix(void)
{
    u8 r, c, sample, key = RELEASED;
    for (r = 0; r < 4; ++r) {
        sample = read_row((u8)~rows[r]);
        if (sample) {
            for (c = 0; c < 4; ++c) {
                if (sample & cols[c]) {
                    if (key != RELEASED) return MULTI;
                    key = (u8)(4 * r + c);
                }
            }
        }
    }
    return key;
}
