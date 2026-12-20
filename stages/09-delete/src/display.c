#include "locker.h"

/* First ten rows follow enum Mode. Additional rows are full, retrieved
 * and the five transient errors. Each line is padded to exactly 16 cells. */
#define FULL_ROW 10u
#define TAKEN_ROW 11u
static char ROM top[][17]={
    "Checking memory ",
    "Welcome to use! ",
    "Set 4-digit PIN ",
    "Repeat PIN      ",
    "Locker no. 1-4  ",
    "Locker # PIN    ",
    "Saving...       ",
    "Locker # stored ",
    "Keys locked     ",
    "EEPROM error    ",
    "All lockers full",
    "Locker # taken  ",
    "Input error     ",
    "PINs differ     ",
    "Incorrect PIN   ",
    "No lockers used ",
    "Invalid locker  "
};
static char ROM bottom[][17]={
    "Please wait     ",
    "STORE or TAKE   ",
    "**** + OK       ",
    "**** + OK       ",
    "? + OK          ",
    "**** + OK       ",
    "Please wait     ",
    "Press TAKE      ",
    "Wait 000 s      ",
    "Check AT24C02   ",
    "Press TAKE      ",
    "Press STORE     ",
    "4 digits     !/3",
    "New PIN      !/3",
    "Retry #      !/3",
    "Press STORE  !/3",
    "Enter 1-4    !/3"
};

char screen_char(u8 pos)
{
    u8 n,col;
    char ch;
    if (admin_ui) return admin_char(pos);
    n=mode;
    if (notice) n=TAKEN_ROW+notice;
    else if (mode==IDLE && occupied==ALL) n=FULL_ROW;
    else if (mode==OPENED && !(occupied & (1u<<selected))) n=TAKEN_ROW;
    col=pos&15u;
    if (mode==FROZEN && pos>=21 && pos<=23) {
        if (pos==21) return '0'+seconds_left/100u;
        if (pos==22) return '0'+(seconds_left/10u)%10u;
        return '0'+seconds_left%10u;
    }
    ch=(pos<16) ? top[n][col] : bottom[n][col];
    if (notice && ch=='!') return (char)('0'+error_number);
    if (ch=='#') return (char)('1'+selected);
    if (ch=='*') return digits>col ? '*' : '_';
    if (ch=='?') return digits>1 ? '!' : (digits ? (char)('0'+entered[0]) : '_');
    if (pos==20 && digits>4 && (mode==FIRST || mode==REPEAT_PIN || mode==UNLOCK))
        return '!';
    return ch;
}
