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
static int lose_bus_at, locker_power_loss, disconnected, protect, damage_at, deny_at;
static byte upper[128];
static unsigned long now,ready_at,redraw,previous_byte,lock_start;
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
                if(programmed==lose_bus_at) disconnected=1;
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
            CHECK(sda && offset>=0xc0 && offset<0xf0);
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
            if(disconnected || now<ready_at) slave_low=0;
            else phase=word==0xa0?1:3;
        } else if(phase==1) {
            CHECK(word>=0xc0 && word<=0xe8 && (word&7)==0);
            offset=word;
            phase=2;
        } else {
            CHECK(pending<8 && offset<0xf0);
            if(!protect && programmed+1!=deny_at)
                ee[offset]=(byte)(word^((programmed+1==damage_at && pending==2)?1:0));
            ++offset;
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
            if(ddram==32 && !strncmp(lcd,"Keys locked     Wait 180 s",26)) lock_start=redraw;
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
        CHECK(cpu.mPC<sizeof rom && peak_sp<200);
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
    ddram=0;
    cpu.mUpperData=upper;
    cpu.mCodeMem=rom;
    cpu.mCodeMemMaxIdx=sizeof rom-1;
    reset(&cpu,false);
    cpu.sfrread[REG_P2]=pins;cpu.sfrread[REG_P3]=pins;
    cpu.sfrwrite[REG_P1]=display;cpu.sfrwrite[REG_P3]=bus;
    prev3=prev1=255;
    key=-1;slave_low=active=pending=0;
    memset(lcd,' ',32);
    wait5(65);
    CHECK(locker_power_loss || w==programmed);
    CHECK(cpu.mSFR[REG_TMOD]==2 && cpu.mSFR[REG_TH0]==0);
}
static void type(const char *keys) {
    while(*keys) {
        char x=*keys++;
        key=x=='S'?10:x=='T'?11:x=='#'?12:x=='X'?13:x=='Y'?14:x=='Z'?15:x-'0';
        wait5(10);key=-1;wait5(10);
    }
}

static void inert(const char *message) {
    int w=programmed;
    byte before[256];
    memcpy(before,ee,sizeof ee);
    boot();expect(message);
    type("ST0123456789#XYZ");key=12;wait5(625);key=-1;wait5(20);
    expect(message);CHECK(w==programmed && !memcmp(ee,before,256));
}
int main(void) {
    int i;
    byte before[256];
    char sample[9];
    for(i=0;i<7;i++)sample[i]='0'+rand()%10;
    sample[7]=0;
    load_hex("SetupObj/setup_check.hex");
    memset(ee,255,sizeof ee);
    ee[0xe0]=0;inert("E0 not blank");
    ee[0xe0]=255;ee[0xe8]=0;inert("E8 not blank");ee[0xe8]=255;
    disconnected=1;inert("EEPROM error");disconnected=0;
    memcpy(before,ee,256);
    for(i=0;i<2;i++){
        protect=i==0;
        boot();expect("Set admin PIN");
        type(sample);type("#");type(sample);type("#");wait5(260);
        if(!i){expect("Write failed");CHECK(!memcmp(before,ee,256));}
        else {expect("PIN set");CHECK(!memcmp(before,ee,224)&&!memcmp(before+232,ee+232,24));}
    }
    inert("PIN already set");
    memcpy(ee+232,ee+224,8);ee[232]^=0x6d;ee[238]^=0xc3;ee[239]^=0x19;
    inert("Undo pending");
    puts("PASS offline emu8051, no hardware, no real PIN, no update on inspection");
    return 0;
}
