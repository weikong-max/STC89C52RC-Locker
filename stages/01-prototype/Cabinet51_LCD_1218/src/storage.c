#include "cabinet.h"

/* Two aligned 8-byte pages per cabinet. A=occupied, B=empty.
 * [tag,sequence,kind,bcd_hi,bcd_lo,~sequence,version,CRC-8].
 * A new page must verify before the previous one is scrubbed.
 * During the overlap the adjacent sequence numbers determine priority.
 * On ambiguous or unrecognized contents stop, never auto-format. */
#define OCC 0xA5u
#define FREE_TAG 0x5Au
#define VERSION 0x31u
#define BLANK 0u
#define VALID 1u
#define INVALID 2u
#define CHECK_TARGET 5u
#define CHECK 0u
#define WRITE_NEW 1u
#define VERIFY_NEW 2u
#define SCRUB 3u
#define VERIFY_BLANK 4u

u8 page_buf[8];
static u8 seq[4], initialized, op, timeout, base, old_addr, new_addr, tag, mask;

static u8 checksum(void)
{
    u8 i, j, crc = 0;
    for (i = 0; i < 7; ++i) {
        crc ^= page_buf[i];
        for (j = 0; j < 8; ++j)
            crc = (u8)((crc << 1) ^ ((crc & 128) ? 7 : 0));
    }
    return crc;
}

static u8 read_record(u8 address)
{
    u8 i;
    if (!ee_read(address)) return INVALID;
    for (i = 0; i < 8 && page_buf[i] == 255; ++i) {}
    if (i == 8) return BLANK;
    if (page_buf[0] != tag || page_buf[6] != VERSION ||
        (u8)(page_buf[1] ^ page_buf[5]) != 255 ||
        page_buf[7] != checksum()) return INVALID;
    if (address & 8) {
        if (page_buf[2] != FREE_TAG || page_buf[3] || page_buf[4])
            return INVALID;
    } else {
        if (page_buf[2] != OCC) return INVALID;
        for (i = 3; i <= 4; ++i)
            if (page_buf[i] > 0x99 || (page_buf[i] & 15) > 9) return INVALID;
    }
    return VALID;
}

u8 nv_load(void)
{
    u8 i, a, b, sa, sb;
    initialized = 0;
    for (i = 0; i < 4; ++i) {
        mask = (u8)(1u << i);
        tag = (u8)(0xD0 + i);
        base = (u8)(NVM_FIRST + 16 * i);
        a = read_record(base);
        sa = page_buf[1];
        b = read_record((u8)(base + 8));
        sb = page_buf[1];
        if (a == INVALID || b == INVALID) return 0;
        seq[i] = 0;
        if (a == BLANK && b == BLANK) continue;
        initialized |= mask;
        if (a == VALID && b == VALID) {
            if ((u8)(sa + 1u) == sb) a = BLANK;
            else if ((u8)(sb + 1u) != sa) return 0;
        }
        if (a == VALID) {
            used |= mask;
            seq[i] = sa;
        } else seq[i] = sb;
    }
    return 1;
}

void nv_begin(void)
{
    op = CHECK;
    mask = (u8)(1u << locker);
    base = (u8)(NVM_FIRST + locker * 16);
    tag = (u8)(0xD0 + locker);
    old_addr = (used & mask) ? base : (u8)(base + 8);
    new_addr = old_addr ^ 8;
}

static u8 pin_matches(void)
{
    return page_buf[3] == (u8)(pin_bcd >> 8) && page_buf[4] == (u8)pin_bcd;
}

u8 nv_step(void)
{
    u8 i, status;
    if (op == CHECK) {
        status = read_record(old_addr);
        if (initialized & mask) {
            if (status != VALID || page_buf[1] != seq[locker]) return NV_BAD;
            if ((used & mask) && !pin_matches()) return NV_WRONG;
        } else if (status != BLANK) return NV_BAD;
        op = CHECK_TARGET;
    } else if (op == CHECK_TARGET) {
        /* Also reject an unexpected page if memory changed after boot. */
        status = read_record(new_addr);
        if (status == INVALID || (status == VALID &&
            (!(initialized & mask) || (u8)(page_buf[1] + 1u) != seq[locker])))
            return NV_BAD;
        op = WRITE_NEW;
    } else if (op == WRITE_NEW) {
        page_buf[0] = tag;
        page_buf[1] = (u8)(seq[locker] + 1u);
        page_buf[2] = (used & mask) ? FREE_TAG : OCC;
        page_buf[3] = (used & mask) ? 0 : (u8)(pin_bcd >> 8);
        page_buf[4] = (used & mask) ? 0 : (u8)pin_bcd;
        page_buf[5] = (u8)~page_buf[1];
        page_buf[6] = VERSION;
        page_buf[7] = checksum();
        if (!ee_write(new_addr)) return NV_BAD;
        timeout = 6;
        op = VERIFY_NEW;
    } else if (op == SCRUB) {
        for (i = 0; i < 8; ++i) page_buf[i] = 255;
        if (!ee_write(old_addr)) return NV_BAD;
        timeout = 6;
        op = VERIFY_BLANK;
    } else {
        /* At most one ACK poll per scheduler tick. */
        if (!ee_ready()) return --timeout ? NV_WAIT : NV_BAD;
        if (op == VERIFY_NEW) {
            if (read_record(new_addr) != VALID ||
                page_buf[1] != (u8)(seq[locker] + 1u) ||
                (!(used & mask) && !pin_matches())) return NV_BAD;
            if (initialized & mask) {
                op = SCRUB;
                return NV_WAIT;
            }
        } else if (read_record(old_addr) != BLANK) return NV_BAD;
        initialized |= mask;
        ++seq[locker];
        return NV_OK;
    }
    return NV_WAIT;
}
