#include "locker.h"

u8 mode, occupied, selected, digits, notice, dirty;
u16 remaining;
u8 seconds_left, error_number;
static u8 part_second, boot_tries;
u8 page[EE_PAGE_SIZE], rows[4];
u8 entered[4];
static u8 first[4];
static u8 store_bad, number_bad, pin_bad, empty_bad;
static u8 candidate, stable, armed, phase, writing_store, delay_ticks;
/* Each success has its own lamp burst, even when the next operation
 * starts immediately. Slow blinking continues on the other doors. */
#define BURST_TICKS (12u*HALF_FLASH)
static u8 flash[4], queued[4];
static u8 ROM columns[4] = { COL1_MASK, COL2_MASK, COL3_MASK, COL4_MASK };
static u8 ROM flags[4] = {1,2,4,8};

u8 decode_matrix(void)
{
    u8 r,c,k;
    k = RELEASED;
    for (r=0; r<4; ++r) {
        if (!rows[r]) continue;
        for (c=0; c<4; ++c) {
            if ((rows[r] & columns[c]) != 0) {
                if (k != RELEASED) return BLOCKED;
                k = (u8)(4*r+c);
            }
        }
    }
    return (k > BACK_KEY && k != RELEASED) ? BLOCKED : k;
}

/* Once a key or chord is accepted, require a stable full release. */
static u8 press(u8 raw)
{
    if (raw == BLOCKED) armed=0;
    if (candidate != raw) {
        candidate=raw;
        stable=0;
    }
    if (stable < DEBOUNCE) ++stable;
    if (stable == DEBOUNCE) {
        if (raw == RELEASED) armed=1;
        else if (armed) {
            armed=0;
            return raw;
        }
    }
    return RELEASED;
}

static void set_mode(u8 next)
{
    mode=next;
    digits=0;
    notice=NONE;
    delay_ticks=0;
    dirty=1;
}

static void clear_secrets(void)
{
    u8 i;
    for (i=0; i<4; ++i) {
        first[i]=0;
        entered[i]=0;
        page[i+2]=0;
    }
}

static void idle(void)
{
    clear_secrets();
    store_bad=number_bad=pin_bad=empty_bad=0;
    set_mode(IDLE);
}

static void failure(u8 count, u8 msg)
{
    clear_secrets();
    digits=0;
    dirty=1;
    if (count>=3) {
        set_mode(FROZEN);
        remaining=FREEZE_TICKS;
        seconds_left=180;
        part_second=TICK_HZ;
        armed=0;
    } else if (msg!=NONE) {
        error_number=count;
        notice=msg;
        delay_ticks=TICK_HZ;
    }
}

static void fault(void)
{
    clear_secrets();
    admin_ui=0;
    set_mode(FAULT);
}

/* One aligned page per locker. Byte 0 is format + zero-based index,
 * byte 1 is state, 2..5 are digits, 6..7 CRC-16/CCITT-FALSE (MSB first).
 * Only an erased page or a validated v1 page is accepted. */
u16 crc16(void)
{
    u16 crc;
    u8 i,j;
    crc=0xffffu;
    for (i=0; i<6; ++i) {
        crc^=(u16)page[i]<<8;
        for (j=0; j<8; ++j) {
            if (crc & 0x8000u) crc=(u16)((crc<<1)^0x1021u);
            else crc=(u16)(crc<<1);
        }
    }
    return crc;
}

#define ADDRESS ((u8)(EE_BASE+selected*EE_PAGE_SIZE))
#define TAG ((u8)(0xd0u+selected))
#define USED 0xa5u
#define INVALID 2u

static u8 read_slot(void)
{
    u8 i;
    u16 crc;
    if (!ee_read(ADDRESS)) return INVALID;
    for (i=0; i<8 && page[i]==0xffu; ++i) {}
    if (i==8) return 0;
    if (page[0]!=TAG || (page[1]!=USED && page[1]!=0)) return INVALID;
    crc=crc16();
    if (page[6]!=(u8)(crc>>8) || page[7]!=(u8)crc) return INVALID;
    for (i=2; i<6; ++i)
        if (page[i]>9 || (!page[1] && page[i])) return INVALID;
    return page[1] ? 1 : 0;
}

static u8 matches_page(void)
{
    u8 i;
    for (i=0; i<4; ++i)
        if (page[i+2]!=entered[i]) return 0;
    return 1;
}

/* Start once. Wait for ACK in subsequent ticks. Only announce success
 * after the complete page has been read back and verified. */
static void save(u8 storing)
{
    u16 crc;
    u8 i;
    writing_store=storing;
    page[0]=TAG;
    page[1]=storing ? USED : 0;
    for (i=0; i<4; ++i) page[i+2]=storing ? entered[i] : 0;
    crc=crc16();
    page[6]=(u8)(crc>>8);
    page[7]=(u8)crc;
    if (!ee_write_start(ADDRESS)) fault();
    else set_mode(WRITING);
}

static void verify(void)
{
    if (!ee_ready()) {
        if (++delay_ticks>=6) fault();
        return;
    }
    if (read_slot()!=writing_store || page[0]!=TAG ||
        (writing_store && !matches_page())) {
        fault();
        return;
    }
    if (writing_store) occupied |= flags[selected];
    else occupied &= (u8)~flags[selected];
    clear_secrets();
    set_mode(OPENED);
    delay_ticks=BURST_TICKS;
    if (flash[selected]) ++queued[selected];
    else flash[selected]=BURST_TICKS;
}

static void confirm(void)
{
    u8 i;
    if (mode==NUMBER) {
        if (digits!=1 || entered[0]<1 || entered[0]>4 ||
                !(occupied & flags[entered[0]-1])) {
            failure(++number_bad,BAD_NUMBER);
            return;
        }
        selected=entered[0]-1;
        number_bad=0;
        set_mode(UNLOCK);
    } else if (mode==UNLOCK) {
        if (digits!=4) failure(++pin_bad,BAD_PIN);
        else if (read_slot()!=1) fault();
        else if (!matches_page()) failure(++pin_bad,BAD_PIN);
        else save(0);
    } else if (digits!=4) {
        set_mode(FIRST);
        failure(++store_bad,BAD_LEN);
    } else if (mode==FIRST) {
        for (i=0; i<4; ++i) first[i]=entered[i];
        set_mode(REPEAT_PIN);
    } else {
        for (i=0; i<4; ++i) {
            if (first[i]!=entered[i]) {
                set_mode(FIRST);
                failure(++store_bad,DIFFERENT);
                return;
            }
        }
        for (selected=0; selected<4; ++selected)
            if (!(occupied & flags[selected])) break;
        if (selected>=4 || read_slot()!=0) fault();
        else save(1);
    }
}

static void handle(u8 key)
{
    if (key==BACK_KEY) {
        /* A navigation step is not a completed transaction. In particular,
         * idle() would reset the retry counters. Never call it here. */
        if (mode==IDLE && !notice) return;
        clear_secrets();
        if (mode==REPEAT_PIN) set_mode(FIRST);
        else if (mode==UNLOCK) set_mode(NUMBER);
        else set_mode(IDLE);
        return;
    }
    if (mode==IDLE) {
        if (key==STORE && occupied!=ALL) {
            empty_bad=0;
            set_mode(FIRST);
        } else if (key==TAKE) {
            if (!occupied) failure(++empty_bad,EMPTY);
            else set_mode(NUMBER);
        }
        return;
    }
    if (key==DELETE_KEY) {
        if (digits) {
            --digits;
            if (digits<sizeof entered) entered[digits]=0;
            dirty=1;
        }
        return;
    }
    if (key>9 && key!=OK_KEY) return;
    /* A new entry may dismiss a transient error without losing a key. */
    notice=NONE;
    delay_ticks=0;
    dirty=1;
    if (key==OK_KEY) confirm();
    else if (digits<4) entered[digits++]=key;
    /* Count extra digits so each DELETE undoes exactly one press. */
    else if (digits<255u) ++digits;
}

/* Called exclusively after the administrator commit has been verified. */
void locker_reset_done(void)
{
    remaining=seconds_left=part_second=0;
    idle();
}
void locker_init(void)
{
    u8 i;
    for (i=0;i<4;++i) flash[i]=queued[i]=0;
    phase=occupied=selected=stable=armed=0;
    boot_tries=part_second=seconds_left=0;
    remaining=0;
    candidate=BLOCKED;
    idle();
    admin_init();
    set_mode(BOOT);
}

void locker_tick(u8 raw)
{
    u8 status,key,i;
    if (++phase==TICK_HZ) phase=0;
    for (i=0;i<4;++i) {
        if (flash[i] && --flash[i]==0 && queued[i]) {
            --queued[i];
            flash[i]=BURST_TICKS;
        }
    }
    if (mode==FAULT) return;
    if (mode==BOOT) {
        /* Allow for an EEPROM still busy at reset. Only unfinished admin transactions need recovery. */
        if (!selected && !admin_ui && !ee_ready()) {
            if (++boot_tries>=10) fault();
            return;
        }
        if (!selected) {
            status=admin_boot();
            if (status==2) fault();
            if (status) return;
        }
        status=read_slot();
        if (status==INVALID) {
            fault();
            return;
        }
        if (status) occupied |= flags[selected];
        if (++selected==4) {
            selected=0;
            idle();
        }
        return;
    }
    key=press(raw);
    if (mode==FROZEN) {
        /* Count down even while an administrator prompt owns the LCD. */
        if (--part_second==0) {
            --seconds_left;
            part_second=TICK_HZ;
            dirty=1;
        }
        if (--remaining==0) {
            candidate=BLOCKED;
            armed=stable=0;
            idle();
            if (!admin_ui) return;
        }
        admin_tick(raw,key);
        return;
    }
    if (admin_tick(raw,key)) return;
    if (mode==WRITING) { verify(); return; }
    if (mode==OPENED) {
        if (key==STORE || key==TAKE) idle();
        else {
            if (--delay_ticks==0) idle();
            return;
        }
    }
    if (notice && --delay_ticks==0) {
        notice=NONE;
        dirty=1;
    }
    if (key!=RELEASED) handle(key);
}

/* One LED per physical locker. 100 ms dark, five 100 ms pulses separated
 * by 100 ms, then restore normal occupied/empty behavior. */
u8 lamps(void)
{
    u8 i,elapsed,lit;
    if (mode==FAULT || mode==BOOT) return 0;
    lit=phase<TICK_HZ/2 ? occupied : 0;
    for (i=0;i<4;++i) {
        if (!flash[i]) continue;
        lit &= (u8)~flags[i];
        elapsed=BURST_TICKS-flash[i];
        if (elapsed<11*HALF_FLASH && ((elapsed/HALF_FLASH)&1u)) lit |= flags[i];
    }
    return lit;
}
