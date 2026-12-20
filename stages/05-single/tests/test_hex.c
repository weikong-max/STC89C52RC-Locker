/* Execute Intel HEX and stimulate external matrix pins only. Decode LCD E. */
#include "emu8051.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char byte;
static struct em8051 cpu;
static byte rom[8192],seen[8192];
static unsigned long now,last_write,raised;
static unsigned mask,addr,cmds,prev,rows,redraw,peak;
static char screen[33];
static unsigned transitions;
static unsigned long edges[256];
#define CHECK(x) do { if (!(x)) {printf("FAIL line %d: %s PC=%04X T=%lu screen=[%.16s][%.16s]\n",__LINE__,#x,cpu.mPC,now,screen,screen+16);exit(1);} }while(0)
#include "parser.inc"

static byte read_matrix(struct em8051 *c,byte reg) {
    int i;
    unsigned value=c->mSFR[reg-128],strobe=(~value>>4)&15;
    CHECK(reg==0xa0 && (value&15)==15 && strobe && !(strobe&(strobe-1)));
    rows|=strobe;
    for(i=0;i<16;i++) if ((mask&(1u<<i)) && (strobe&(1u<<(i/4))))
        value&=~(1u<<(i%4));
    return (byte)value;
}
static void lcd(struct em8051 *c,byte reg) {
    static const byte setup[]={48,48,48,56,8,1,6,12};
    unsigned v=c->mSFR[REG_P1],b=c->mSFR[REG_P3],d=c->mSFR[REG_P0];
    CHECK((b&0xfc)==0xfc && (v&0xee)==0xee);
    CHECK(reg==0x90 || reg==0xb0 || reg==0x80);
    if(reg!=0x90) {CHECK(!(v&1));return;}
    if ((prev^v)&16) {
        CHECK(transitions<256);
        edges[transitions++]=now;
    }
    if(v&1) {CHECK(!(b&2));raised=now;}
    if((prev&1) && !(v&1) && raised) {
        CHECK(!(b&2) && now-raised>=2 && now-last_write>=40);
        if(cmds<8) {
            CHECK(!(b&1) && setup[cmds]==d);
            if(!cmds) CHECK(now>=46080);
            if(cmds==1) CHECK(now-last_write>=3800);
            if(cmds==6) CHECK(now-last_write>=1500);
            cmds++;
        } else if (!(b&1)) {
            CHECK(d==128 || d==192);
            addr=d-128;
            if (!addr) redraw++;
        } else {
            CHECK(addr<16 || (addr>=64 && addr<80));
            screen[addr<16 ? addr : addr-48]=(char)d;
            addr++;
        }
        last_write=now;
    }
    prev=v;
}
static void run(unsigned keys,unsigned ms) {
    unsigned long n=(9216UL*ms)/10;
    mask=keys;
    while(n--) {
        ++now;
        CHECK(cpu.mPC<sizeof rom);
        tick(&cpu);
        CHECK((cpu.mSFR[REG_P3]&0xc0)==0xc0);
        if(cpu.mSFR[REG_SP]>peak)peak=cpu.mSFR[REG_SP];
        CHECK(peak<128);
    }
}
static void boot(void) {
    reset(&cpu,false);
    memset(screen,' ',32);
    now=last_write=raised=rows=cmds=addr=redraw=transitions=0;prev=0xfe;
    cpu.sfrread[REG_P2]=read_matrix;
    cpu.sfrwrite[REG_P0]=cpu.sfrwrite[REG_P1]=cpu.sfrwrite[REG_P3]=lcd;
    run(0,180);
    CHECK(rows==15 && cmds==8 && redraw==1);
    CHECK(!strcmp(screen,"Locker 1 empty  Press STORE     "));
    CHECK((cpu.mSFR[REG_P1]&16) && !transitions);
}
static void expect(const char *first,const char *second) {
    char wanted[40];
    CHECK(strlen(first)<=16 && strlen(second)<=16);
    sprintf(wanted,"%-16s%-16s",first,second);
    CHECK(!strcmp(screen,wanted));
}
static void key(unsigned k) {
    CHECK(k<16);
    run(1u<<k,75);run(0,40);
}
static void type(const char *s) {
    const char *keys="0123456789ST#xyz", *ptr;
    while(*s) {
        ptr=strchr(keys,*s++);
        CHECK(ptr);
        key((unsigned)(ptr-keys));
    }
}
static void show(const char *keys,const char *first,const char *second) {
    type(keys);
    expect(first,second);
    printf("PASS %-17s [%.16s] [%.16s]\n",keys,screen,screen+16);
}
static void interval(unsigned i,unsigned ms) {
    unsigned long ticks=edges[i]-edges[i-1],target=ms*9216UL/10;
    CHECK(ticks+1500>target && ticks<target+1500);
}
static void check_burst(int storing) {
    unsigned i;
    /* On success there is a 100 ms off gap before the first pulse. */
    CHECK(!(~cpu.mSFR[REG_P1]&16));
    transitions=0;
    run(0,960); /* 90 ms from key() + 960 = 1050, in last dark interval */
    CHECK(transitions==10 && (cpu.mSFR[REG_P1]&16));
    for(i=1;i<10;i++)interval(i,100);
    run(0,1400);
    if(storing) {
        CHECK(transitions==13);
        interval(11,500);interval(12,500);
        puts("PASS LED0 five flashes then slow, 500 ms half-period");
    } else {
        CHECK(transitions==10 && (cpu.mSFR[REG_P1]&16));
        puts("PASS LED0 five flashes then continuously off");
    }
}
int main(int argc,char **argv) {
    unsigned i;
    CHECK(argc==2);
    load_hex(argv[1]);
    cpu.mCodeMem=rom;
    cpu.mCodeMemMaxIdx=sizeof rom-1;
    boot();
    puts("S=STORE T=TAKE #=OK. Tests run through P2 switches and LCD pins.");
    show("S0123","New PIN","PIN  ****   OK");
    show("#","Repeat PIN","PIN  ____   OK");
    show("0123#","Locker 1 stored","Press TAKE");
    check_burst(1);
    show("S","Locker 1 full","Press TAKE");
    show("T1#","Locker 1 PIN","PIN  ____   OK");
    show("0124#","Wrong PIN","PIN  ____   OK");
    show("0123#","Locker 1 taken","Press STORE");
    check_burst(0);
    show("T","Locker 1 empty","Press STORE");
    show("S4567#4567#","Locker 1 stored","Press TAKE");
    show("T1#0123#","Wrong PIN","PIN  ____   OK");
    show("4567#","Locker 1 taken","Press STORE");
    puts("PASS reuse with a different PIN. Original 0123 cannot open the new record.");

    boot();
    type("TTTTxyz");expect("Locker 1 empty","Press STORE");
    type("S");run(1,3000);expect("New PIN","PIN  *___   OK");
    run(0,10);run(1,90);run(2,80);run(0,40);
    run(3,90);run(0,50);run(4,10);run(0,45);
    type("xyz");expect("New PIN","PIN  *___   OK");
    puts("PASS hold, bounce, overlapping keys, short glitch, inactive keys");
    show("12#","Need 4 digits","PIN  ____   OK");
    show("01234#","Need 4 digits","PIN  ____   OK");
    show("0123#012#","Need 4 digits","PIN  ____   OK");
    show("0123#01234#","Need 4 digits","PIN  ____   OK");
    show("0123#0124#","PIN mismatch","PIN  ____   OK");
    show("0000#","Repeat PIN","PIN  ____   OK");
    show("0000#","Locker 1 stored","Press TAKE");
    show("T2#","Only locker 1","ID   _      OK");
    show("01#","Only locker 1","ID   _      OK");
    show("#","Only locker 1","ID   _      OK");
    type("1#");expect("Locker 1 PIN","PIN  ____   OK");
    show("000#","Need 4 digits","PIN  ____   OK");
    show("00000#","Need 4 digits","PIN  ____   OK");
    for(i=0;i<5;++i) {type("1000#");expect("Wrong PIN","PIN  ____   OK");}
    show("0000#","Locker 1 taken","Press STORE");
    puts("PASS no lockout on repeated errors, PIN length, new round, leading zeros");
    boot();
    type("S0123#0123#");expect("Locker 1 stored","Press TAKE");
    boot();
    show("T","Locker 1 empty","Press STORE");
    type("S0123#0123#T1#0123#");expect("Locker 1 taken","Press STORE");
    run(0,2400);CHECK(transitions==20 && (cpu.mSFR[REG_P1]&16));
    printf("PASS RAM reset, rapid back-to-back transactions, other LED pins idle, P3.6/7 high, SP peak %u\n",peak);
    puts("OFFLINE ONLY - physical SW11 continuity and board behavior are not verified.");
    return 0;
}
