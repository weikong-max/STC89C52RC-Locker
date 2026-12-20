/* Native, deterministic peripheral doubles. No serial or device access. */
#include "locker.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static u8 memory[256];
static int reads, writes, bad_read, bad_write, busy, corrupt, tests;
#define CHECK(v) do { ++tests; if (!(v)) {printf("FAIL line %d: %s (mode %u, selected %u, digits %u)\n",__LINE__,#v,mode,selected,digits); exit(1);} } while(0)
u8 ee_read(u8 addr)
{
    ++reads;
    CHECK(addr>=0xc0 && addr<=0xe8 && !(addr&7));
    if (bad_read) return 0;
    memcpy(page,memory+addr,8);
    return 1;
}
u8 ee_write_start(u8 addr)
{
    CHECK(addr>=0xc0 && addr<=0xd8 && !(addr&7));
    if (bad_write) return 0;
    ++writes;
    memcpy(memory+addr,page,8);
    if (corrupt) memory[addr+2]^=1;
    return 1;
}
u8 ee_ready(void) { if (busy>0) { --busy; return 0; } return 1; }

static void ticks(int n,u8 k) { while (n-->0) locker_tick(k); }
static u8 raw_key(int k) {
    memset(rows,0,sizeof rows);
    rows[k/4]=(u8)(1u<<(k%4));
    return decode_matrix();
}
static void down(int k) { ticks(DEBOUNCE,raw_key(k)); }
static void key(int k) { down(k); ticks(5,RELEASED); }
static void seq(const char *s) {
    while (*s) {
        int c=*s++;
        key(c=='B' ? BACK_KEY : c=='S' ? STORE : c=='T' ? TAKE : c=='#' ? OK_KEY : (u8)(c-'0'));
    }
}
static void screen(const char *s,const char *t) {
    int i;
    char ch;
    for (i=0;i<32;++i) {
        ch=screen_char((u8)i);
        CHECK(ch>=32 && ch<=126);
        if (i<16 && s) CHECK(ch==(i<(int)strlen(s) ? s[i] : ' '));
        if (i>=16 && t) CHECK(ch==(i-16<(int)strlen(t) ? t[i-16] : ' '));
    }
}
static void reboot(void) {
    int w=writes;
    locker_init();
    ticks(12,RELEASED);
    CHECK(writes==w);
}
static void blank(void) {
    memset(memory,0xff,sizeof memory);
    reads=writes=busy=corrupt=bad_read=bad_write=0;
    reboot();
    CHECK(occupied==0 && mode==IDLE && reads==6 && lamps()==0);
    screen("Welcome to use!","STORE or TAKE");
}
static void flash_end(int id,int storing) {
    int i,edges=0,previous=0,lit,on=0;
    int mask=1<<(id-1);
    CHECK(mode==OPENED && selected==id-1 && !!(occupied & mask)==storing);
    CHECK(!(lamps()&mask));
    while (mode==OPENED) {
        lit=!!(lamps()&mask);
        if (lit && !previous) ++edges;
        if (lit) ++on;
        previous=lit;
        locker_tick(RELEASED);
    }
    CHECK(edges==5 && on==100 && !previous && mode==IDLE);
    on=0;
    for (i=0;i<200;++i) {
        if (lamps()&mask) ++on;
        locker_tick(RELEASED);
    }
    CHECK(on==(storing?100:0));
}
static void store_pin(const char *s,int id) {
    seq("S"); CHECK(mode==FIRST);
    seq(s); key(OK_KEY); CHECK(mode==REPEAT_PIN);
    seq(s); key(OK_KEY);
    flash_end(id,1);
}
static void retrieve(int id,const char *s) {
    key(TAKE); CHECK(mode==NUMBER);
    key(id); key(OK_KEY); CHECK(mode==UNLOCK && selected==id-1);
    seq(s); key(OK_KEY);
    flash_end(id,0);
    CHECK(!memcmp(memory+0xc0+(id-1)*8+1,"\0\0\0\0\0",5));
}
static void freeze(int full) {
    int i,w=writes;
    u8 m=occupied;
    CHECK(mode==FROZEN && remaining==36000u);
    screen("Keys locked","Wait 180 s");
    for(i=1;i<=35999;++i) {
        locker_tick((i>35990) ? STORE : ((i%16)<8 ? raw_key((i/16)%16) : RELEASED));
        CHECK(seconds_left==180-i/200);
        CHECK(mode==FROZEN && remaining==36000u-i && m==occupied && writes==w);
    }
    locker_tick(STORE);
    CHECK(mode==IDLE && remaining==0);
    ticks(40,STORE);
    CHECK(mode==IDLE && writes==w && occupied==m);
    ticks(DEBOUNCE,RELEASED);
    if(full) screen("All lockers full","Press TAKE");
    else screen("Welcome to use!","STORE or TAKE");
}
int main(void) {
    int k,i,w;
    CHECK(sizeof(u16)==2 && sizeof(u8)==1);
    blank();
    for(k=0;k<16;++k) {
        CHECK(raw_key(k)==((u8)k<=BACK_KEY?(u8)k:BLOCKED));
        printf("SW%02d R%dC%d = %s PASS\n",k+1,1+k/4,1+k%4,
          (const char*[]){"0","1","2","3","4","5","6","7","8","9","STORE","TAKE","OK","DELETE","BACK","disabled"}[k]);
    }
    rows[0]=3;
    CHECK(decode_matrix()==BLOCKED);
    key(STORE);
    key(15);
    ticks(3,7);ticks(DEBOUNCE,RELEASED);
    CHECK(digits==0);
    ticks(200,7); ticks(2,RELEASED); ticks(60,7); ticks(60,1);
    CHECK(digits==1 && entered[0]==7);
    ticks(DEBOUNCE,RELEASED);ticks(4,BLOCKED);ticks(20,1);
    CHECK(digits==1);
    screen("Set 4-digit PIN","*___ + OK");
    puts("PASS debounce, hold, bounce, rollover, chord suppression, PIN masking");
    blank();
    key(DELETE_KEY); CHECK(mode==IDLE && writes==0);
    seq("S"); key(DELETE_KEY); CHECK(!digits && mode==FIRST);
    seq("0129"); key(15);CHECK(digits==4);
    ticks(3,raw_key(13)); ticks(5,RELEASED);CHECK(digits==4);
    ticks(710,raw_key(13)); CHECK(digits==3 && entered[3]==0);
    ticks(5,RELEASED);screen("Set 4-digit PIN","***_ + OK");
    seq("345");key(13);CHECK(digits==5 && screen_char(20)=='!');
    key(13);CHECK(digits==4 && screen_char(20)==' ');
    seq("#0129");key(13);CHECK(mode==REPEAT_PIN && digits==3 && !writes);
    seq("3#");flash_end(1,1);
    seq("T12"); key(13);CHECK(mode==NUMBER && digits==1 && entered[0]==1);
    key(13);key(13);CHECK(mode==NUMBER && !digits);
    seq("1#0128");key(13);CHECK(mode==UNLOCK && digits==3 && writes==1);
    seq("3#");flash_end(1,0);
    seq("TT");key(13);down(TAKE);CHECK(mode==FROZEN);
    ticks(5,RELEASED);key(13);CHECK(mode==FROZEN && remaining==35985 && writes==2);
    puts("PASS SW14 debounce, long hold, extra digits, empty, both entries, number, take, locked and count preserved");
    blank();
    seq("BTB");CHECK(mode==IDLE && !notice && !writes);
    seq("TBT");CHECK(mode==FROZEN && !writes);
    seq("B");CHECK(mode==FROZEN && remaining==35985);
    blank();seq("S1#BS12#BS123#");CHECK(mode==FROZEN && !writes);
    blank();store_pin("0123",1);
    seq("T9#BT0#BT2#");CHECK(mode==FROZEN && writes==1);
    reboot();seq("T1#8888#BBT1#8888#B1#8888#");
    CHECK(mode==FROZEN && writes==1 && occupied==1);
    puts("PASS SW15 never clears empty, setup, number or unlock errors; cannot cancel freeze");
    reboot();seq("TBS1234#12");
    CHECK(mode==REPEAT_PIN && digits==2);
    ticks(3,raw_key(14));ticks(5,RELEASED);CHECK(mode==REPEAT_PIN);
    ticks(850,raw_key(14));CHECK(mode==FIRST && !digits);
    ticks(5,RELEASED);seq("2BT1#12B");CHECK(mode==NUMBER && !digits);
    CHECK(!memcmp(entered,"\0\0\0\0",4));seq("B");
    CHECK(mode==IDLE && occupied==1 && writes==1);
    seq("S9876#9876");down(OK_KEY);CHECK(mode==WRITING);
    busy=4;ticks(5,RELEASED);key(BACK_KEY);
    CHECK(mode==OPENED && occupied==3 && writes==2);
    puts("PASS SW15 TAKE->idle->STORE, repeat->first, unlock->number, hold, no writes or undo");
    blank();
    busy=2;store_pin("0007",1);
    CHECK(writes==1 && !memcmp(memory+0xc2,"\0\0\0\7",4));
    store_pin("0000",2);store_pin("2345",3);store_pin("9876",4);
    CHECK(occupied==15 && writes==4);
    screen("All lockers full","Press TAKE");
    seq("SS"); CHECK(mode==IDLE && writes==4);
    reboot(); CHECK(occupied==15);
    for(i=0,k=0;i<200;++i) { k+=lamps()==15; locker_tick(RELEASED); }
    CHECK(k==100);
    retrieve(3,"2345"); retrieve(2,"0000");
    store_pin("0012",2);store_pin("7654",3);
    reboot(); retrieve(1,"0007"); retrieve(2,"0012");
    retrieve(3,"7654"); retrieve(4,"9876");
    reboot(); CHECK(occupied==0 && writes==12);
    puts("PASS leading zeros, 0000, full, TAKE while full, lowest free of 2 holes, 5 fast pulses, slow/off, simulated restart and PIN recovery");
    blank();
    seq("S123#"); CHECK(mode==FIRST && notice==BAD_LEN);
    ticks(200,RELEASED);screen("Set 4-digit PIN","____ + OK");
    seq("1234#12345#");CHECK(mode==FIRST && notice==BAD_LEN);
    seq("0123#0124"); down(OK_KEY); freeze(0);
    CHECK(writes==0);
    puts("PASS 3 failed store rounds (first/second length and mismatch), 35999 locked, 36000 idle, held key suppressed");
    seq("S12345#1234#123#");CHECK(mode==FIRST);
    seq("0007#0007#");flash_end(1,1);
    seq("T2#");CHECK(mode==NUMBER && digits==0);
    seq("01#");CHECK(mode==NUMBER);
    seq("5");down(OK_KEY);freeze(0);
    puts("PASS 3 bad numbers (empty, extra digit, range), 180 s and exact resume");
    seq("T#0#1#");CHECK(mode==UNLOCK);
    seq("007#");CHECK(mode==UNLOCK && selected==0 && notice==BAD_PIN);
    seq("1234#");CHECK(mode==UNLOCK && selected==0);
    seq("00070");down(OK_KEY);freeze(0);
    CHECK(writes==1);
    puts("PASS separate number/PIN counters, stay on selected slot, 3 bad PINs including length, 180 s and exact resume");
    retrieve(1,"0007");
    seq("T");screen("No lockers used","Press STORE  1/3");ticks(200,RELEASED);
    seq("T");CHECK(mode==IDLE && notice==EMPTY);
    down(TAKE);freeze(0);
    puts("PASS empty TAKE x3 including rapid taps and expiry of notice, 180 s and exact resume");
    seq("TT");store_pin("1111",1);store_pin("2222",2);
    store_pin("3333",3);store_pin("4444",4);
    seq("T9#9#9");down(OK_KEY);freeze(1);
    seq("T4#1111#2222#4444#");flash_end(4,0);
    puts("PASS full standby after freeze, valid entry breaks error runs, retries stay on slot 4");
    blank();
    seq("TT");screen("No lockers used","Press STORE  2/3");
    seq("S1234#1235#");screen("PINs differ","New PIN      1/3");
    seq("0123#0123#");CHECK(mode==OPENED && selected==0);
    seq("T3#");screen("Invalid locker","Enter 1-4    1/3");
    seq("0#");screen("Invalid locker","Enter 1-4    2/3");
    seq("1#9999#");screen("Incorrect PIN","Retry 1      1/3");
    seq("0123#");CHECK(mode==OPENED && occupied==0 && writes==2);
    ticks(500,RELEASED);CHECK(lamps()==0);
    puts("PASS count prompts, separate categories, new command accepted during flashing");
    blank();
    seq("S0123#0123#T1#0123#");
    w=0;
    { int last=lamps(),lit;
      CHECK(mode==OPENED && !occupied && writes==2);
      /* The first burst already started. Check final idle. */
      for(i=0;i<500;++i) {
          locker_tick(RELEASED);lit=lamps();
          if(lit && !last) ++w;
          last=lit;
      }
      CHECK(w>=5 && !lamps() && mode==IDLE);
    }
    puts("PASS rapid reuse and queued LED response");
    blank();memory[0xc0]=1;reboot();CHECK(mode==FAULT && writes==0);
    screen("EEPROM error","Check AT24C02");
    blank();bad_read=1;reboot();CHECK(mode==FAULT && writes==0);
    blank();bad_write=1;seq("S1111#1111#");CHECK(mode==FAULT && !occupied);
    blank();corrupt=1;seq("S1111#1111#");CHECK(mode==FAULT && !occupied);
    reboot();CHECK(mode==FAULT);
    blank();busy=99;seq("S1111#1111#");ticks(10,RELEASED);CHECK(mode==FAULT);
    blank();store_pin("5555",1);memory[0xc4]^=1;
    w=writes;seq("T1#5555#");CHECK(mode==FAULT && w==writes);
    for (i=0;i<256;++i) if (i<0xc0 || i>=0xe0) CHECK(memory[i]==0xff);
    puts("PASS unknown format, NACK, busy timeout, CRC damage, read-back failure, no boot writes and bounded addresses");
    printf("PASS %d checks. Native C logic + RAM EEPROM, not physical hardware.\n",tests);
    return 0;
}
