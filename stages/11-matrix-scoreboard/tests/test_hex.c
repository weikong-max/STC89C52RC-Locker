/* Pin-level regression of the release HEX. No firmware variables are read. */
#include "emu8051.h"
#include <stdio.h>
#include <stdlib.h>
typedef unsigned char byte;
static struct em8051 cpu;
static byte rom[8192],seen[8192];
static unsigned long now,slots,last_select,last_off,jmin=9999,jmax;
static unsigned position,peak_sp,have_select,scans;
#define CHECK(c) do { if (!(c)) {printf("FAIL line %d: %s PC=%04X cycles=%lu slot=%lu\n",__LINE__,#c,cpu.mPC,now,slots);exit(1);} } while (0)
#include "parser.inc"

static unsigned active_row,scan_reads;
static void output(struct em8051 *c,byte reg) {
    unsigned v=c->mSFR[reg-128];
    if (reg==0xa0) {
        CHECK(v==255 || v==239 || v==223 || v==191 || v==127);
        active_row=v;
        return;
    }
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

static unsigned a,b,building,buttons,reads;
static byte port(struct em8051 *c,byte reg) {
    CHECK(reg==0xa0 && c->mSFR[REG_P2]==active_row);
    unsigned row=reads%4;
    CHECK(active_row==(255u^(16u<<row)));
    ++reads; ++scan_reads;
    return (byte)(active_row & ~((buttons>>(row*4)) & 15u));
}
static void boot(void) {
    reset(&cpu,false);
    cpu.sfrwrite[REG_P0]=cpu.sfrwrite[REG_P1]=output;
    cpu.sfrwrite[REG_P2]=cpu.sfrwrite[REG_P3]=output;
    cpu.sfrread[REG_P2]=port; reads=0;
    have_select=scans=slots=0;
    last_select=last_off=0;
    a=b=9999;
}
static void run(unsigned press, unsigned frames) {
    static const unsigned digits[]={63,6,91,79,102,109,125,7,127,111};
    unsigned long end=slots+8*frames,timeout=now+2048UL*(frames+5);
    buttons=press;
    while(slots<end) {
        ++now;
        CHECK(now<timeout && cpu.mPC<sizeof rom);
        tick(&cpu);
        if(cpu.mSFR[REG_SP]>peak_sp) peak_sp=cpu.mSFR[REG_SP];
        CHECK(peak_sp<128);
        if(have_select && now-last_select==110) {
            unsigned k,m=cpu.mSFR[REG_P0];
            if(!slots && !m) continue;
            CHECK(position==(slots&7));
            for(k=0;k<10 && digits[k]!=m;++k) {}
            CHECK(k<10);
            if(!(position&3)) building=0;
            building=building*10+k;
            if(position==3) a=building;
            if(position==7) b=building;
            ++slots;
        }
    }
}
static void expect(unsigned x,unsigned y) {
    if (a!=x || b!=y) printf("Expected %04u %04u, read %04u %04u\n",x,y,a,b);
    CHECK(a==x && b==y);
}
static void tap(unsigned mask) { run(mask,15); run(0,15); }
int main(int argc,char **argv) {
    unsigned i;
    CHECK(argc==2);
    load_hex(argv[1]);
    cpu.mCodeMem=rom;
    cpu.mCodeMemMaxIdx=sizeof rom-1;
    boot();
    run(1,50); expect(0,0); run(0,20);
    tap(4);expect(0,0);
    for(i=0;i<8;++i){run(1,5);run(0,3);}
    expect(0,0);run(0,15);
    run(1,900);expect(1,0);
    run(0,4);run(1,15);expect(1,0);
    run(0,15);tap(1);tap(2);expect(2,1);
    for(i=4;i<16;++i){tap(1u<<i);expect(2,1);}
    run(3,20);run(2,20);run(0,20);expect(2,1);
    tap(9);tap(8|256);expect(2,1);
    puts("PASS matrix P2.4..7 -> P2.0..3, SW1 left, SW2 right, SW5..16 ignored, chords, bounce, 2 s hold");
    run(4,900);expect(2,0);run(0,20);
    tap(8);expect(0,0);tap(8);expect(0,0);tap(4);expect(2,0);
    tap(4);expect(1,0);tap(4);tap(4);expect(0,0);
    puts("PASS SW3 undo once on hold, SW4 clear both, undo clear, empty undo ignored");
    for(i=0;i<101;i++)tap(1);
    for(i=0;i<12;i++)tap(2);
    expect(101,12);tap(8);expect(0,0);tap(4);expect(101,12);
    for(i=0;i<7;i++)tap(4);
    expect(101,5);tap(4);expect(101,5);
    tap(2);expect(101,6);tap(4);expect(101,5);
    boot();run(0,30);tap(4);expect(0,0);
    CHECK(scan_reads>9000);
    printf("PASS decimal carry, 8 snapshots, reset; %u row reads, Y7..Y0 blanking, %lu..%lu cycles/slot, peak SP %u\n",scan_reads,jmin,jmax,peak_sp);
    puts("PASS LCD E low, cabinet LEDs inactive, no P3 writes, no EEPROM transactions");
    puts("OFFLINE ONLY. Physical wiring, current and button response require inspection.");
    return 0;
}
