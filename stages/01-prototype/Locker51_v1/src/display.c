#include "locker.h"

/* Zero-terminated rows, padded with spaces on output. '#' is the
 * selected locker, '?' a visible number and '*' a masked digit. */
static char ROM top[][17]={
    "Checking memory", "Welcome to use!", "Set 4-digit PIN",
    "Repeat PIN", "Locker no. 1-4", "Locker # PIN", "Saving...",
    "Use locker #", "Operation failed", "EEPROM error",
    "All lockers full", "Take from #", "Input error", "PINs differ",
    "Incorrect PIN", "No occupied"
};
static char ROM bottom[][17]={
    "Please wait", "STORE or TAKE", "**** + OK",
    "**** + OK", "? + OK", "**** + OK", "Please wait",
    "Door open", "Try again later", "Check AT24C02",
    "Press TAKE", "Door open", "Need 4 digits", "Set PIN again",
    "Try again", "locker"
};
char screen_char(u8 pos)
{
    char ROM *s;
    u8 n,col,i;
    char ch;
    n=mode;
    if (notice) n=11+notice;
    else if (mode==IDLE && occupied==ALL) n=10;
    else if (mode==OPENED && !(occupied & (1u<<selected))) n=11;
    col=pos&15u;
    if (pos<16) s=top[n];
    else s=bottom[n];
    for (i=0; i<col; ++i) if (!s[i]) return ' ';
    ch=s[col];
    if (!ch) return ' ';
    if (ch=='#') return (char)('1'+selected);
    if (ch=='*') return digits>col ? '*' : '_';
    if (ch=='?') return digits>1 ? '!' : (digits ? (char)('0'+entered[0]) : '_');
    if (pos==20 && digits>4 && (mode==FIRST || mode==REPEAT_PIN || mode==UNLOCK))
        return '!';
    return ch;
}

