/* Administrator overlay. One scheduler step per call, no serial interface.
 * The foreground locker mode is never replaced by the overlay. */
#include "locker.h"

enum View { OFF, LOGIN, PICK, OLD, NEW_BOX, AGAIN_BOX, NEW_ADMIN, AGAIN_ADMIN,
            SAVING, DENIED, LIMIT, NO_BOX, DIFFER, FAILED, DONE, CHANGED,
            CHOOSE, INSTALLED, UNAVAILABLE, RECOVER };
enum Op { NONE_OP, BACKUP, APPLY, COMMIT, RESTORE, CANCEL_TX, INSTALL };
#define HOLD (3u*TICK_HZ)
#define TIMEOUT (30u*TICK_HZ)
#define SIGN 0xA9u
#define BUS_WAIT 8u
u8 admin_ui;
static u8 enabled, fails, count, dest, op, waiting, retries, cold;
static u16 held, pause_ticks, timeout;
static u8 input_buf[8], replacement[8], prior[8];

static void show(u8 view)
{
    u8 i;
    admin_ui=view;
    count=0;
    timeout=TIMEOUT;
    for(i=0;i<8;++i) input_buf[i]=0;
    dirty=1;
}

static void finish(u8 view)
{
    u8 i;
    op=NONE_OP;
    for(i=0;i<8;++i) prior[i]=replacement[i]=page[i]=0;
    show(view);
    timeout=TICK_HZ;
}

void admin_init(void)
{
    enabled=fails=cold=0;
    pause_ticks=held=0;
    finish(OFF);
}

static u8 blank_page(void)
{
    u8 i;
    for(i=0;i<8;++i) if(page[i]!=255) return 0;
    return 1;
}
static void seal(void)
{
    u16 c;
    c=crc16();
    page[6]=(u8)(c>>8);
    page[7]=(u8)c;
}
static u8 intact(void)
{
    u16 c;
    c=crc16();
    return page[6]==(u8)(c>>8) && page[7]==(u8)c;
}
/* BCD, not encryption. Unused nibbles are zero; length is significant. */
static u8 valid_admin(void)
{
    u8 i,x;
    if(page[0]!=SIGN || page[1]<6 || page[1]>8 || !intact()) return 0;
    for(i=0;i<8;++i) {
        x=page[2+i/2];
        x=(i&1)?(x&15):(x>>4);
        if(x>9 || (i>=page[1] && x)) return 0;
    }
    return 1;
}
static void encode(void)
{
    u8 i;
    if(dest==EE_ADMIN) {
        page[0]=SIGN;
        page[1]=count;
        for(i=0;i<4;++i) page[i+2]=(input_buf[i*2]<<4)|input_buf[i*2+1];
    } else {
        page[0]=0xd0u+(dest-EE_BASE)/8;
        page[1]=0xa5;
        for(i=0;i<4;++i) page[i+2]=input_buf[i];
    }
    seal();
}

/* Undo is the original page with a distinct tag and CRC domain.
 * The same transform decodes it. A valid journal always wins at boot. */
static void transform(void)
{
    page[0]^=0x6d;
    page[6]^=0xc3;
    page[7]^=0x19;
}
static u8 match(u8 newer)
{
    u8 i,diff;
    diff=0;
    for(i=0;i<8;++i) diff|=page[i]^(newer?replacement[i]:prior[i]);
    return !diff;
}
static void remember(u8 newer)
{
    u8 i;
    for(i=0;i<8;++i)
        if(newer) replacement[i]=page[i];
        else prior[i]=page[i];
}
static u8 valid_old(void)
{
    u8 i;
    if(dest==EE_ADMIN) return valid_admin();
    if(page[0]!=0xd0u+(dest-EE_BASE)/8 || page[1]!=0xa5 || !intact()) return 0;
    for(i=2;i<=5;++i) if(page[i]>9) return 0;
    return 1;
}

static void start(u8 next)
{
    op=next;
    waiting=retries=0;
}
static void rollback(void)
{
    start(RESTORE);
    show(RECOVER);
    timeout=0;
}
/* Keep normal operations blocked if the bus is still unavailable.
 * A late NACK can mean the chip already accepted some/all bytes. */
static void retry_later(void)
{
    waiting=retries=0;
    show(RECOVER);
    timeout=TICK_HZ;
}
static void tx_step(void)
{
    u8 i,addr,ok;
    if (admin_ui==RECOVER && timeout) {
        if (--timeout) return;
    }
    addr=(op==APPLY || op==RESTORE || op==INSTALL)?dest:EE_UNDO;
    if(!waiting) {
        if(!ee_ready()) {
            if(++retries<BUS_WAIT) return;
            if(op==BACKUP || op==INSTALL) finish(FAILED);
            else if(op==APPLY || op==COMMIT) rollback();
            else retry_later();
            return;
        }
        if(op==RESTORE && ee_read(dest) && match(0)) {
            start(CANCEL_TX);
            return;
        }
        for(i=0;i<8;++i) {
            if(op==COMMIT || op==CANCEL_TX) page[i]=255;
            else if(op==BACKUP || op==RESTORE) page[i]=prior[i];
            else page[i]=replacement[i];
        }
        if(op==BACKUP) transform();
        waiting=ee_write_start(addr)?1:2;
        retries=0;
        return;
    }
    if(!ee_ready() || !ee_read(addr)) {
        if(++retries<BUS_WAIT) return;
        if(op==APPLY) rollback();
        else if(op==COMMIT || op==INSTALL) {
            /* Unknown commit outcome. Read again, never assume success. */
            show(RECOVER);
            retries=0;
            timeout=TICK_HZ;
        } else if(op==BACKUP) start(CANCEL_TX);
        else retry_later();
        return;
    }
    if(op==BACKUP) {
        transform();
        if(waiting==1 && match(0)) start(APPLY);
        else {
            transform();
            if(blank_page()) finish(FAILED);
            else start(CANCEL_TX);
        }
    } else if(op==APPLY) {
        if(waiting==1 && match(1)) start(COMMIT);
        else rollback();
    } else if(op==RESTORE) {
        if(match(0)) start(CANCEL_TX);
        else retry_later();
    } else if(op==CANCEL_TX) {
        if(!blank_page()) retry_later();
        else finish(cold?OFF:FAILED);
    } else if(op==INSTALL) {
        ok=match(1);
        finish(ok?INSTALLED:FAILED);
    } else {
        if(!blank_page()) rollback();
        else if(dest==EE_ADMIN) finish(CHANGED);
        else {
            locker_reset_done();
            finish(DONE);
        }
    }
}

/* Return 0 when ordinary slot reads may start, 1 when busy, 2 on I/O fault. */
u8 admin_boot(void)
{
    if(op) { tx_step(); return 1; }
    cold=0;
    if(!ee_read(EE_UNDO)) return 2;
    if(!blank_page()) {
        transform();
        if(page[0]==SIGN) dest=EE_ADMIN;
        else if(page[0]>=0xd0 && page[0]<=0xd3)
            dest=EE_BASE+(page[0]-0xd0)*8;
        else dest=0;
        if(dest && valid_old()) {
            /* Never replay a cabinet journal without an enrolled board. */
            remember(0);
            if(dest!=EE_ADMIN && (!ee_read(EE_ADMIN) || !valid_admin())) return 2;
            cold=1;
            rollback();
            return 1;
        }
        /* Foreign data: leave it untouched, disable admin. */
#ifdef ENROLL
        show(UNAVAILABLE);
#endif
        return 0;
    }
    if(!ee_read(EE_ADMIN)) return 2;
    enabled=valid_admin();
#ifdef ENROLL
    dest=EE_ADMIN;
    show(blank_page()?CHOOSE:UNAVAILABLE);
#endif
    return 0;
}

static void authenticate(void)
{
    if(!ee_read(EE_ADMIN) || !valid_admin()) { finish(FAILED); return; }
    remember(0);
    dest=EE_ADMIN;
    encode();
    if(count<6 || count>8 || !match(0)) {
        if(++fails>=3) {
            pause_ticks=FREEZE_TICKS;
            finish(LIMIT);
        } else finish(DENIED);
        return;
    }
    fails=0;
    if(admin_ui==OLD) show(NEW_ADMIN);
    else show(PICK);
}
static void select_box(void)
{
    u8 k;
    k=input_buf[0];
    if(count!=1 || k>4) { show(NO_BOX); return; }
    if(!k) { show(OLD); return; }
    --k;
    if(!(occupied & (1u<<k))) { show(NO_BOX); return; }
    dest=EE_BASE+8*k;
    show(NEW_BOX);
}
static void submit(void)
{
    u8 first_time;
    if(admin_ui==LOGIN || admin_ui==OLD) { authenticate(); return; }
    if(admin_ui==PICK || admin_ui==NO_BOX) { select_box(); return; }
    first_time=(admin_ui==NEW_BOX || admin_ui==NEW_ADMIN || admin_ui==CHOOSE);
    if((dest==EE_ADMIN && (count<6 || count>8)) ||
       (dest!=EE_ADMIN && count!=4)) { finish(DIFFER); return; }
    encode();
    if(first_time) {
        remember(1);
        show(dest==EE_ADMIN?AGAIN_ADMIN:AGAIN_BOX);
        return;
    }
    if(!match(1)) { finish(DIFFER); return; }
    if(!ee_read(EE_UNDO) || !blank_page() || !ee_read(dest)) {
        finish(FAILED); return;
    }
#ifdef ENROLL
    if(!blank_page() || dest!=EE_ADMIN) { finish(UNAVAILABLE); return; }
    start(INSTALL);
#else
    if(!valid_old() || (dest==EE_ADMIN && !match(0))) {
        finish(FAILED); return;
    }
    if(match(1)) { finish(DIFFER); return; }
    remember(0);
    start(BACKUP);
#endif
    show(SAVING);
}

/* Called only in editable views. Dropping back to the menu must
 * discard staged digits. The repeat-admin step alone still needs the
 * verified old page for the second comparison before writing. */
static void back_step(void)
{
    u8 i,next;
    for(i=0;i<8;++i) {
        replacement[i]=page[i]=0;
        if(admin_ui!=AGAIN_ADMIN) prior[i]=0;
    }
#ifdef ENROLL
    next=CHOOSE;
#else
    switch(admin_ui) {
        case AGAIN_BOX:   next=NEW_BOX; break;
        case NEW_BOX:
        case OLD:         next=PICK; break;
        case AGAIN_ADMIN: next=NEW_ADMIN; break;
        case NEW_ADMIN:   next=OLD; break;
        default:          next=OFF; break;
    }
#endif
    show(next);
}

/* The original lock timer runs in locker_tick even during a transaction.
 * Start a hold only on a debounced new press, never on a held submit. */
u8 admin_tick(u8 raw,u8 key)
{
    if(pause_ticks && !--pause_ticks) fails=0;
    if(op) { tx_step(); return 1; }
    if(!admin_ui) {
        if(!enabled || (mode!=IDLE && mode!=FROZEN) || raw!=OK_KEY) held=0;
        else {
            if(key==OK_KEY) held=DEBOUNCE;
            else if(held) ++held;
            if(held>=HOLD) {
                held=0;
                if(pause_ticks) finish(LIMIT);
                else show(LOGIN);
                return 1;
            }
        }
        return 0;
    }
    if(admin_ui==INSTALLED || admin_ui==UNAVAILABLE) return 1;
    if(admin_ui==DENIED || admin_ui==LIMIT || admin_ui==DIFFER ||
       admin_ui==FAILED || admin_ui==DONE || admin_ui==CHANGED) {
        if(!--timeout) {
#ifdef ENROLL
            if(admin_ui==DIFFER) show(CHOOSE);
            else show(UNAVAILABLE);
#else
            finish(OFF);
#endif
        }
        return 1;
    }
    if(!--timeout || key==STORE) {
#ifdef ENROLL
        finish(CHOOSE);
        timeout=TIMEOUT;
#else
        finish(OFF);
#endif
        return 1;
    }
    if(key==BACK_KEY) { back_step(); return 1; }
    if(key==DELETE_KEY) {
        if(count) {
            --count;
            /* Clear the unused suffix as encode() packs all eight digits. */
            if(count<sizeof input_buf) input_buf[count]=0;
            timeout=TIMEOUT;
            dirty=1;
        }
        return 1;
    }
    if(key==OK_KEY) submit();
    else if(key<10) {
        timeout=TIMEOUT;
        if(count<8) input_buf[count++]=key;
        else if(count<255u) ++count;
        dirty=1;
    }
    return 1;
}

static char ROM captions[][17]={
    "                ","Admin PIN       ","Box 1-4 0:Admin ","Old admin PIN   ",
    "Box # new PIN   ","Box # repeat    ","New admin PIN   ","Repeat admin PIN",
    "Saving...       ","Access denied   ","Admin blocked   ","Invalid box     ",
    "Check new PIN   ","Save failed     ","Box PIN changed ","Admin updated   ",
    "Set admin PIN   ","PIN set         ","Setup stopped   ","Restoring...    "
};
char admin_char(u8 pos)
{
    u8 n,w,col;
    char ch;
    n=admin_ui;
    if(pos<16) {
        ch=captions[n][pos];
        if(ch=='#') return '1'+(dest-EE_BASE)/8;
        return ch;
    }
    col=pos-16;
    if(n==SAVING || n==RECOVER) return "Please wait     "[col];
    if(n==INSTALLED) return "Load runtime    "[col];
    if(n==UNAVAILABLE) return "Check memory    "[col];
    if(n==LIMIT) return "Try again later "[col];
    if(n==DENIED || n==DIFFER || n==FAILED || n==DONE || n==CHANGED)
        return "                "[col];
    if(n==PICK || n==NO_BOX) {
        if(!col) return count>1?'!':(count?'0'+input_buf[0]:'_');
        return "  OK Store:Back "[col];
    }
    w=(n==NEW_BOX || n==AGAIN_BOX)?4:8;
    if(col<w) return col<count?'*':'_';
    if(col==w && count>w) return '!';
    /* During a freeze keep seconds visible beside the masked PIN. */
    if(mode==FROZEN) {
        if(col==12) return '0'+seconds_left/100u;
        if(col==13) return '0'+(seconds_left/10u)%10u;
        if(col==14) return '0'+seconds_left%10u;
        return "         OK 000s"[col];
    }
    if(w==8) return "         6-8 OK "[col];
    return "         + OK   "[col];
}

