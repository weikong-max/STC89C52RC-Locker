/* Run Keil's actual Intel HEX on emu8051. Only the simulated P0..P3
 * pins are observed/driven. No firmware symbols or memory shortcuts. */
#include "emu8051.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef unsigned char byte;
static struct em8051 cpu;
static byte rom[8192],seen[8192],ee[256];
static int key=-1,prev3,prev1,ddram,active,nb,slave_low,offset;
static int phase,word,programmed,pending,peak_sp,blink[4];
static char lcd[33];
static unsigned long now,ready_at,redraw,previous_byte;
#define CHECK(c) do { if (!(c)) {printf("FAIL line %d: %s PC=%04X cycles=%lu LCD=[%.16s][%.16s]\n",__LINE__,#c,cpu.mPC,now,lcd,lcd+16);exit(1);} } while (0)
static void load_hex(const char *path) {
    FILE *file=fopen(path,"r");
    char s[600];
    unsigned val[260],i,addr,n,sum,count=0,end=0;
    CHECK(file);
    while (fgets(s,sizeof s,file)) {
        CHECK(!end && s[0]==':' && sscanf(s+1,"%2x",&n)==1);
        sum=0;
        for(i=0;i<n+5;++i) {
            CHECK(sscanf(s+1+2*i,"%2x",&val[i])==1);
            sum+=val[i];
        }
        CHECK((sum&255)==0);
        addr=256*val[1]+val[2];
        if (val[3]==1) {CHECK(n==0 && addr==0);end=1;continue;}
        CHECK(val[3]==0 && addr+n<=sizeof rom);
        for(i=0;i<n;++i) {
            CHECK(!seen[addr+i]);
            seen[addr+i]=1;
            rom[addr+i]=(byte)val[i+4];
            count++;
        }
    }
    fclose(file);
    CHECK(end && rom[0]==2 && rom[11]==2);
    printf("PASS Intel HEX checksum/overlap/EOF/vectors, %u bytes\n",count);
}
static byte pins(struct em8051 *c,byte reg) {
    byte latch=c->mSFR[reg-128];
    if(reg==0xa0 && key>=0 && !(latch&(0x10<<(key/4))))
        latch&=~(1<<(key%4));
    if(reg==0xb0 && slave_low) latch&=0x7f;
    return latch;
}
static void bus(struct em8051 *c,byte reg) {
    int v=c->mSFR[REG_P3],sda=v>>7,scl=(v>>6)&1;
    int old=prev3;
    (void)reg;
    prev3=v;
    if (scl && (old&64) && ((old^v)&128)) {
        if (!sda) { active=1; phase=nb=word=slave_low=0; }
        else {
            if(pending) {
                CHECK(pending==8);
                programmed++;
                pending=0;
                ready_at=now+4608; /* 5 ms */
            }
            slave_low=active=0;
        }
        return;
    }
    if(!active || !((old^v)&64)) return;
    if(!scl) { slave_low=0;return; }
    if(nb<8) {
        if(phase==3) {
            CHECK(sda && offset>=0xc0 && offset<0xe0);
            slave_low=!(ee[offset]&(128>>nb));
        } else word=word*2+sda;
        nb++;
        return;
    }
    if(phase==3) {
        ++offset;
        if(sda) {
            CHECK((offset&7)==0);
            phase=4;
        }
    } else {
        CHECK(sda && phase<3);
        slave_low=1;
        if(phase==0) {
            CHECK(word==0xa0 || word==0xa1);
            if(now<ready_at) slave_low=0;
            else phase=word==0xa0?1:3;
        } else if(phase==1) {
            CHECK(word>=0xc0 && word<=0xd8 && (word&7)==0);
            offset=word;
            phase=2;
        } else {
            CHECK(pending<8 && offset<0xe0);
            ee[offset++]=(byte)word;
            pending++;
        }
    }
    nb=word=0;
}
static void display(struct em8051 *c,byte reg) {
    int v=c->mSFR[REG_P1],d=c->mSFR[REG_P0],b=c->mSFR[REG_P3],i;
    (void)reg;
    for(i=0;i<4;++i) if((prev1&~v)&(16<<i)) ++blink[i];
    if((prev1&1) && !(v&1) && !(b&2)) {
        CHECK(now-previous_byte>=38);
        previous_byte=now;
        if(b&1) {
            CHECK(ddram>=0 && ddram<32 && d>=32 && d<=126);
            lcd[ddram++]=(char)d;
        } else if(d==0x80) { ddram=0;redraw=now; }
        else if(d==0xc0) ddram=16;
        else if(d==1) memset(lcd,' ',32);
        else CHECK(d==0x30 || d==0x38 || d==0x08 || d==0x06 || d==0x0c);
    }
    prev1=v;
}
static void run(unsigned long cycles) {
    while(cycles--) {
        tick(&cpu); ++now;
        if(cpu.mSFR[REG_SP]>peak_sp) peak_sp=cpu.mSFR[REG_SP];
        CHECK(cpu.mPC<sizeof rom && peak_sp<128);
    }
}
static void wait5(int steps) { run(4608UL*steps); }
static void expect(const char *s) {
    printf("LCD [%.16s] [%.16s]\n",lcd,lcd+16);
    CHECK(!strncmp(lcd,s,strlen(s)));
}
static void boot(void) {
    int w=programmed;
    memset(&cpu,0,sizeof cpu);
    cpu.mCodeMem=rom;
    cpu.mCodeMemMaxIdx=sizeof rom-1;
    reset(&cpu,false);
    cpu.sfrread[REG_P2]=pins;cpu.sfrread[REG_P3]=pins;
    cpu.sfrwrite[REG_P1]=display;cpu.sfrwrite[REG_P3]=bus;
    prev3=prev1=255;
    key=-1;slave_low=active=pending=0;
    memset(lcd,' ',32);
    wait5(65);
    CHECK(w==programmed);
    CHECK(cpu.mSFR[REG_TMOD]==2 && cpu.mSFR[REG_TH0]==0);
}
static void type(const char *keys) {
    while(*keys) {
        char x=*keys++;
        key=x=='S'?10:x=='T'?11:x=='#'?12:x=='X'?13:x=='Y'?14:x=='Z'?15:x-'0';
        wait5(10);key=-1;wait5(10);
    }
}
static void put(const char *seq,int i) {
    int p=programmed;
    type("S");
    blink[i]=0;
    type(seq);expect("Use locker");
    CHECK(lcd[11]=='1'+i && programmed==p+1);
    wait5(190);
    CHECK(blink[i]==5);
    wait5(65);
}
static void lockout(const char *name,const char *expected) {
    int count=programmed;
    unsigned long start=redraw;
    expect("Operation failed");
    type("TS123#");
    key=11;
    wait5(35700);
    expect("Operation failed");
    wait5(250);
    expect(expected);
    CHECK(programmed==count);
    CHECK(redraw-start>165883392UL && redraw-start<165892608UL);
    printf("PASS %s lockout + held key: %.6f s between LCD redraws at 921600 machine cycles/s\n",name,(redraw-start)/921600.0);
    key=-1;
    wait5(12);
}
int main(int argc,char **argv) {
    CHECK(argc==2);
    load_hex(argv[1]);
    memset(ee,255,sizeof ee);
    boot();expect("Welcome");
    type("XYZ");expect("Welcome");
    type("TTT");
    lockout("empty TAKE","Welcome");
    type("S12#1234#12#1234#4321#");
    lockout("store rounds","Welcome");
    put("0007#0007#",0);
    type("T1#1234#123#00070#");
    lockout("PIN","Welcome");
    put("1234#1234#",1);
    put("5678#5678#",2);
    put("9999#9999#",3);
    expect("All lockers full");type("S");expect("All lockers full");
    boot();expect("All lockers full");
    CHECK((cpu.mSFR[REG_P1]&0xf0)==0);
    wait5(100);CHECK((cpu.mSFR[REG_P1]&0xf0)==0xf0);
    type("T1#");expect("Locker 1 PIN");
    type("1000#");expect("Incorrect PIN");
    type("0007");expect("Locker 1 PIN");CHECK(!strncmp(lcd+16,"****",4));
    type("#");expect("Take from 1");
    wait5(250);
    CHECK(programmed==5 && (cpu.mSFR[REG_P1]&16));
    expect("Welcome");
    put("4321#4321#",0);
    expect("All lockers full");
    puts("PASS P2 keys 0..9/STORE/TAKE/OK/disabled, 8-bit LCD, AT24 page writes and reboot, LED edges, full and reuse");
    type("T0#0#0#");
    lockout("locker number","All lockers full");
    CHECK(programmed==6);
    printf("PASS emu8051, peak SP 0x%02X. No hardware connected.\n",peak_sp);
    return 0;
}
