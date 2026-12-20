/* Pin-level regression of the release HEX. No firmware variables are read. */
#include "emu8051.h"
#include <stdio.h>
#include <stdlib.h>
typedef unsigned char byte;
static struct em8051 cpu;
static byte rom[8192],seen[8192],coverage[8];
static unsigned long now,slots,last_select,last_off,at[3],jmin=9999,jmax;
static unsigned position,peak_sp,have_select,scans;
#define CHECK(c) do { if (!(c)) {printf("FAIL line %d: %s PC=%04X cycles=%lu slot=%lu\n",__LINE__,#c,cpu.mPC,now,slots);exit(1);} } while (0)
#include "parser.inc"

#define ONE_CYCLE 63000UL
#define CYCLES_17_5S 16128000UL
static unsigned expected(unsigned frame, unsigned digit) {
    static const byte digits[]={63,6,91,79,102,109,125,7,127,111};
    if (frame<1800) return digits[digit+1];
    if (frame<3600) return (frame-1800)/225==digit ? 255 : 0;
    if (frame<5400) return 1u<<((frame-3600)/225);
    if (frame<7650) return digits[(frame-5400)/225];
    return 0;
}
static void output(struct em8051 *c,byte reg) {
    unsigned v=c->mSFR[reg-128];
    CHECK(reg==0x80 || reg==0x90);
    if (reg==0x80) {
        if (!v) last_off=now;
        else CHECK(have_select && now-last_select>=2 && now-last_select<100);
        return;
    }
    CHECK(c->mSFR[REG_P0]==0 && last_off>last_select);
    CHECK((v&0xf1)==0xf0);
    if (!(c->mSFR[REG_TCON]&16)) return; /* One startup write precedes TR0. */
    CHECK(now-last_off>=2);
    if (have_select) {
        unsigned long delta=now-last_select;
        CHECK(delta>240 && delta<272);
        if (delta<jmin) jmin=delta;
        if (delta>jmax) jmax=delta;
    }
    position=7-((v>>1)&7);
    CHECK(position==(scans&7));
    ++scans;
    have_select=1;
    last_select=now;
}
static void sample(void) {
    unsigned m=cpu.mSFR[REG_P0];
    if (!slots && !m) return; /* Ignore all-off startup frames. */
    CHECK(position==(slots&7));
    CHECK(m==expected((slots%ONE_CYCLE)/8,position));
    coverage[position]|=(byte)m;
    if (slots%ONE_CYCLE==0) at[slots/ONE_CYCLE]=now;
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
    for (now=1;slots<2*ONE_CYCLE+8;++now) {
        CHECK(now<33000000UL && cpu.mPC<sizeof rom);
        tick(&cpu);
        if (cpu.mSFR[REG_SP]>peak_sp) peak_sp=cpu.mSFR[REG_SP];
        CHECK(peak_sp<128);
        if (have_select && now-last_select==100) sample();
    }
    for(i=0;i<8;++i) CHECK(coverage[i]==255);
    for(i=1;i<=2;++i) {
        unsigned long length=at[i]-at[i-1];
        CHECK(length>=CYCLES_17_5S-10 && length<=CYCLES_17_5S+10);
        printf("PASS cycle %u: %lu ticks, %.6f seconds at 11.0592 MHz / 12\n",i,length,length/921600.0);
    }
    printf("PASS %lu slots, left-to-right Y7..Y0, all masks incl. blank and restart\n",slots);
    printf("PASS blank before select, slot interval %lu..%lu machine cycles, peak SP %u\n",jmin,jmax,peak_sp);
    puts("PASS P1.0 low and P1.7..4 high after init; no P2/P3 writes");
    puts("OFFLINE ONLY: no physical display, brightness, current or STC hardware verified");
    return 0;
}

