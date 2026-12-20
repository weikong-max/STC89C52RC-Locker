#include "locker.h"

#define STORE 10u
#define TAKE  11u
#define OK    12u

enum { IDLE, FIRST, REPEAT, NUMBER, VERIFY };
enum { EMPTY, NEW_PIN, REENTER, MISMATCH, LENGTH_ERR, STORED, FULL,
       SELECT_ID, INVALID_ID, ENTER_PIN, WRONG, TAKEN, STORE_HINT,
       TAKE_HINT, PIN_LINE, ID_LINE, OVERFLOW };
static const char code text[][17]={
    "Locker 1 empty  ",
    "New PIN         ",
    "Repeat PIN      ",
    "PIN mismatch    ",
    "Need 4 digits   ",
    "Locker 1 stored ",
    "Locker 1 full   ",
    "Locker number   ",
    "Only locker 1   ",
    "Locker 1 PIN    ",
    "Wrong PIN       ",
    "Locker 1 taken  ",
    "Press STORE     ",
    "Press TAKE      ",
    "PIN  ____   OK  ",
    "ID   _      OK  ",
    "Too many! OK    "
};

/* Fixed-length digit arrays. No built-in PIN or nonvolatile state. */
static u8 phase, title, occupied, length;
static u8 typed[4], first[4], saved[4];
static u8 lit, remaining;
static unsigned int pulses;

static void enter(u8 next,u8 message)
{
    u8 i;
    phase=next;
    title=message;
    length=0;
    for (i=0;i<4;++i) {
        typed[i]=0;
        if (next!=REPEAT) first[i]=0;
    }
}

void locker_init(void)
{
    u8 i;
    for (i=0;i<4;++i) saved[i]=0;
    occupied=lit=remaining=0;
    pulses=0;
    enter(IDLE,EMPTY);
}

/* Count half-periods independently of the UI. Queue a second burst if
 * someone enters the next command before the first burst finishes. */
static void flash_five(void)
{
    if (!pulses) {lit=0; remaining=20;}
    pulses+=10;
}

static void animate(void)
{
    if (!remaining || --remaining) return;
    if (pulses) {
        lit=!lit;
        --pulses;
        remaining=20;               /* 100 ms */
    } else if (occupied) {
        lit=!lit;
        remaining=100;              /* 500 ms */
    } else lit=0;
}

u8 lamp_on(void) {return lit;}

static void confirm(void)
{
    u8 i;
    if (phase==NUMBER) {
        if (length==1 && typed[0]==1) enter(VERIFY,ENTER_PIN);
        else enter(NUMBER,INVALID_ID);
        return;
    }
    if (length!=4) {
        if (phase==VERIFY) enter(VERIFY,LENGTH_ERR);
        else enter(FIRST,LENGTH_ERR);
        return;
    }
    if (phase==FIRST) {
        for (i=0;i<4;++i) first[i]=typed[i];
        enter(REPEAT,REENTER);
    } else if (phase==REPEAT) {
        for (i=0;i<4;++i) {
            if (typed[i]!=first[i]) {enter(FIRST,MISMATCH);return;}
        }
        for (i=0;i<4;++i) saved[i]=typed[i];
        occupied=1;
        enter(IDLE,STORED);
        flash_five();
    } else if (phase==VERIFY) {
        for (i=0;i<4;++i) {
            if (typed[i]!=saved[i]) {enter(VERIFY,WRONG);return;}
        }
        for (i=0;i<4;++i) saved[i]=0;
        occupied=0;
        enter(IDLE,TAKEN);
        flash_five();
    }
}

u8 locker_step(u8 key)
{
    u8 limit;
    animate();
    if (key>OK) return 0;
    if (phase==IDLE) {
        if (key==STORE) {
            if (occupied) enter(IDLE,FULL);
            else enter(FIRST,NEW_PIN);
        } else if (key==TAKE) {
            if (!occupied) enter(IDLE,EMPTY);
            else enter(NUMBER,SELECT_ID);
        } else return 0;
    } else if (key==OK) confirm();
    else if (key<10) {
        limit=(phase==NUMBER) ? 1 : 4;
        if (length>limit) return 0;  /* Keep invalid until OK. */
        if (length<limit) typed[length]=key;
        ++length;
        if (phase==FIRST) title=NEW_PIN;
        if (phase==NUMBER) title=SELECT_ID;
        if (phase==VERIFY) title=ENTER_PIN;
    } else return 0;
    return 1;
}

u8 locker_cell(u8 p)
{
    if (p<16) return text[title][p];
    p-=16;
    if (phase==IDLE) return text[occupied ? TAKE_HINT : STORE_HINT][p];
    if (phase==NUMBER) {
        if (length>1) return text[OVERFLOW][p];
        if (p==5 && length) return '0'+typed[0];
        return text[ID_LINE][p];
    }
    if (length>4) return text[OVERFLOW][p];
    if (p>=5 && p<5+length) return '*';
    return text[PIN_LINE][p];
}
