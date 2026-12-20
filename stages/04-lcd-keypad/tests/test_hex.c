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
    CHECK((b&0xfc)==0xfc && (v&0xfe)==0xfe);
    CHECK(reg==0x90 || reg==0xb0 || reg==0x80);
    if(reg!=0x90) {CHECK(!(v&1));return;}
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
        if(cpu.mSFR[REG_SP]>peak)peak=cpu.mSFR[REG_SP];
        CHECK(peak<128);
    }
}
static void boot(void) {
    reset(&cpu,false);
    memset(screen,' ',32);
    now=last_write=raised=rows=cmds=addr=redraw=prev=0;
    cpu.sfrread[REG_P2]=read_matrix;
    cpu.sfrwrite[REG_P0]=cpu.sfrwrite[REG_P1]=cpu.sfrwrite[REG_P3]=lcd;
    run(0,180);
    CHECK(rows==15 && cmds==8 && redraw==1);
    CHECK(!strcmp(screen,"KEY TEST        PRESS A KEY     "));
    puts("PASS boot KEY TEST / PRESS A KEY, 8-bit init, four row strobes");
}
static void expect(unsigned key,unsigned count) {
    static const char *name[]={"0","1","2","3","4","5","6","7","8","9","STORE","TAKE","OK","UNUSED 1","UNUSED 2","UNUSED 3"};
    char wanted[40];
    sprintf(wanted,"%-16sCOUNT %05u     ",name[key],count);
    CHECK(!strcmp(screen,wanted));
}
int main(int argc,char **argv) {
    unsigned i,n;
    CHECK(argc==2);
    load_hex(argv[1]);
    cpu.mCodeMem=rom;
    cpu.mCodeMemMaxIdx=sizeof rom-1;
    boot();
    for(i=0;i<16;i++) {
        run(1u<<i,105);
        expect(i,i<13?i+1:13);
        CHECK(redraw==i+2);
        printf("PASS SW%02u [%.16s][%.16s]\n",i+1,screen,screen+16);
        run(0,45);
    }
    run(1,3000);expect(0,14);
    run(0,10);run(1,100);expect(0,14);
    run(2,95);expect(0,14);
    run(0,45);run(1,95);expect(0,15);
    run(0,45);run(1u<<15,230);expect(15,15);
    run(0,45);run(2,90);expect(1,16);
    run(0,45);n=redraw;
    run(4,12);run(0,45);run(3,80);run(1,100);
    run(0,45);run(0x8001,90);run(0,45);
    expect(1,16);CHECK(redraw==n);
    puts("PASS 3s hold, release bounce, held-key swap, re-press, no stale chars, short press, chords");
    for(i=17;i<=101;i++){run(4,80);run(0,40);expect(2,i);}
    puts("PASS count carry to 00101");
    boot();run(1u<<12,90);expect(12,1);
    printf("PASS restart count, 16x2 writes only, P3.6/7 unchanged, LED pins inactive, peak SP %u\n",peak);
    puts("OFFLINE ONLY. LCD visibility, switches, wiring and contacts require board testing.");
    return 0;
}
