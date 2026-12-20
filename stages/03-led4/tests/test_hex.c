/* Pin-level regression of the release HEX. No firmware variables are read. */
#include "emu8051.h"
#include <stdio.h>
#include <stdlib.h>
typedef unsigned char byte;
static struct em8051 cpu;
static byte rom[8192],seen[8192];
static unsigned long now,slots,previous,at[3];
static unsigned peak_sp,init;
#define CHECK(c) do { if (!(c)) {printf("FAIL line %d: %s PC=%04X cycles=%lu slot=%lu\n",__LINE__,#c,cpu.mPC,now,slots);exit(1);} } while (0)
#include "parser.inc"

/* Two 10-second cycles plus one slot. Independent phase expectations. */
static void output(struct em8051 *c,byte reg) {
    unsigned v=c->mSFR[reg-128], expected=0, mask, ms;
    CHECK(reg==0x80 || reg==0x90);
    if(reg==0x80) { CHECK(!v && !init); init=1; return; }
    CHECK(init && c->mSFR[REG_P0]==0 && (v&15)==14);
    if(!(c->mSFR[REG_TCON]&16)) {CHECK(v==254);init=2;return;}
    CHECK(init==2);
    if(slots) CHECK(now-previous>=252 && now-previous<=260);
    previous=now;
    if(!(slots%36000)) at[slots/36000]=now;
    ms=(slots%36000)*10UL/36;
    mask=128>>(slots%4);
    if(ms<4000) expected=128>>(ms/1000);
    if(ms>=5000 && ms<6000 && (ms%200)<100) expected=240;
    if(ms>=6000 && ms<9000 && (ms%1000)<500) expected=240;
    CHECK((v^254)==(expected&mask));
    ++slots;
}

int main(int argc,char **argv) {
    unsigned i;
    CHECK(argc==2);
    load_hex(argv[1]);
    cpu.mCodeMem=rom;
    cpu.mCodeMemMaxIdx=sizeof rom-1;
    reset(&cpu,false);
    cpu.sfrwrite[REG_P0]=cpu.sfrwrite[REG_P1]=output;
    cpu.sfrwrite[REG_P2]=cpu.sfrwrite[REG_P3]=output;
    for(now=1;slots<72001;++now) {
        CHECK(now<19000000UL && cpu.mPC<sizeof rom);
        tick(&cpu);
        if(cpu.mSFR[REG_SP]>peak_sp) peak_sp=cpu.mSFR[REG_SP];
        CHECK(peak_sp<128);
    }
    for(i=1;i<=2;++i) {
        unsigned long t=at[i]-at[i-1];
        CHECK(t>=9215996UL && t<=9216004UL);
        printf("PASS cycle %u = %.6f seconds (11.0592MHz / 12)\n",i,t/921600.0);
    }
    printf("PASS %lu slots, P1.7 -> P1.4, gap, 5 fast then 3 slow, gap, wrap\n",slots);
    printf("PASS <=1 low LED pin, P0 blank, P1.0 low, no P2/P3 writes, peak SP %u\n",peak_sp);
    puts("OFFLINE ONLY: check hardware polarity and series current before bench test");
    return 0;
}
