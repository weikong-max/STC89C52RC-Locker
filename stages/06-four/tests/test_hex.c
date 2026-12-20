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
static int disconnected, protect;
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
            if(disconnected || now<ready_at) slave_low=0;
            else phase=word==0xa0?1:3;
        } else if(phase==1) {
            CHECK(word>=0xc0 && word<=0xd8 && (word&7)==0);
            offset=word;
            phase=2;
        } else {
            CHECK(pending<8 && offset<0xe0);
            if(!protect) ee[offset]=(byte)word;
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
    ddram=0;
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
    byte prior[256];
    int j;
    memcpy(prior,ee,sizeof ee);
    type("S");
    blink[i]=0;
    type(seq);expect("Locker ");
    CHECK(lcd[7]=='1'+i && !strncmp(lcd+9,"stored",6) && programmed==p+1);
    for(j=0;j<256;j++) if(j<0xc0+8*i || j>=0xc8+8*i) CHECK(ee[j]==prior[j]);
    CHECK(ee[0xc0+8*i]==0xd0+i && ee[0xc1+8*i]==0xa5);
    for(j=0;j<4;++j) CHECK(ee[0xc2+8*i+j]==seq[j]-'0');
    wait5(190);
    CHECK(blink[i]==5);
    wait5(65);
}
static void lockout(const char *name,const char *expected) {
    int count=programmed;
    unsigned long start=lock_start;
    expect("Keys locked");
    type("TS123#");
    key=11;
    wait5(17700);
    expect("Keys locked");
    CHECK(!strncmp(lcd+16,"Wait 091 s",10));
    wait5(18000);
    expect("Keys locked");
    CHECK(!strncmp(lcd+16,"Wait 001 s",10));
    wait5(250);
    expect(expected);
    CHECK(programmed==count);
    CHECK(redraw-start>165883392UL && redraw-start<165892608UL);
    printf("PASS %s lockout + held key: %.6f s between LCD redraws at 921600 machine cycles/s\n",name,(redraw-start)/921600.0);
    key=-1;
    wait5(12);
}
/* Compare the entire EEPROM, including unrelated bytes, before and after each release. */
static void take_one(unsigned id,const char *pin) {
    byte before[256];
    char selection[]="T1#", line[]="Locker 1 taken";
    unsigned base=0xc0+8*(id-1),n;
    int w=programmed;
    selection[1]=line[7]=(char)('0'+id);
    memcpy(before,ee,sizeof ee);
    type(selection);
    CHECK(!strncmp(lcd,"Locker ",7) && lcd[7]==selection[1]);
    type(pin);type("#");expect(line);
    CHECK(programmed==w+1);
    for(n=0;n<sizeof ee;n++) if(n<base || n>=base+8) CHECK(ee[n]==before[n]);
    CHECK(ee[base]==0xd0+id-1 && !memcmp(ee+base+1,"\0\0\0\0\0",5));
    blink[id-1]=0;
    wait5(195);
    CHECK(blink[id-1]==5);
    wait5(240);
    CHECK(blink[id-1]==5 && (cpu.mSFR[REG_P1]&(16<<(id-1))));
    printf("PASS release %u only, all 248 other bytes unchanged, 5 flashes then off\n",id);
}
int main(int argc,char **argv) {
    byte backup[256];
    int n;
    CHECK(argc==2);
    load_hex(argv[1]);
    memset(ee,255,sizeof ee);
    memset(ee,0x53,0xc0);
    memset(ee+0xe0,0x78,32);
    boot();expect("Welcome");
    type("XYZ");expect("Welcome");
    type("T");expect("No lockers used");CHECK(!strncmp(lcd+16,"Press STORE  1/3",16));
    type("T");expect("No lockers used");CHECK(!strncmp(lcd+16,"Press STORE  2/3",16));
    type("T");
    lockout("empty TAKE","Welcome");
    type("S12#1234#12#1234#4321#");
    lockout("store rounds","Welcome");
    put("0123#0123#",0);
    type("T1#1234#123#01230#");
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
    type("0123");expect("Locker 1 PIN");CHECK(!strncmp(lcd+16,"****",4));
    type("#");expect("Locker 1 taken");
    wait5(250);
    CHECK(programmed==5 && (cpu.mSFR[REG_P1]&16));
    expect("Welcome");
    put("4321#4321#",0);
    expect("All lockers full");
    puts("PASS P2 keys 0..9/STORE/TAKE/OK/disabled, 8-bit LCD, AT24 page writes and reboot, LED edges, full and reuse");
    type("T0#0#0#");
    lockout("locker number","All lockers full");
    CHECK(programmed==6);
    boot();
    take_one(4,"9999");
    take_one(2,"1234");
    boot();expect("Welcome");CHECK((cpu.mSFR[REG_P1]&0xf0)==0xa0);
    type("T4#");expect("Invalid locker");
    type("3#0123#");expect("Incorrect PIN");
    CHECK(!strncmp(lcd+16,"Retry 3      1/3",16));
    type("5678#");expect("Locker 3 taken");wait5(250);
    put("0000#0000#",1);
    put("3456#3456#",2);
    boot();
    take_one(2,"0000");
    take_one(3,"3456");
    take_one(1,"4321");
    boot();expect("Welcome");
    type("T");expect("No lockers used");
    for(n=0;n<256;++n) {
        if(n<0xc0) CHECK(ee[n]==0x53);
        if(n>=0xe0) CHECK(ee[n]==0x78);
    }
    puts("PASS low-number priority, reboot restores mixed occupancy, no writes outside C0..DF");
    type("S0123#0123#");expect("Locker 1 stored");
    boot();expect("Welcome");
    type("T1#0124#");expect("Incorrect PIN");
    type("0123#");expect("Locker 1 taken");
    wait5(250);
    puts("PASS reboot immediately after stored message, wrong PIN rejected, 0123 accepted");
    blink[0]=0;
    type("S0012#0012#T1#0012#");expect("Locker 1 taken");wait5(525);
    CHECK(blink[0]==10 && (cpu.mSFR[REG_P1]&0xf0)==0xf0);
    puts("PASS fast store/take during feedback, ten distinct LED0 pulses");
    /* With two non-adjacent free slots, the lower ID must win. */
    put("0123#0123#",0);
    put("4567#4567#",1);
    put("8901#8901#",2);
    put("2345#2345#",3);
    boot();
    take_one(4,"2345");
    take_one(2,"4567");
    boot();
    put("0001#0001#",1);
    type("T2#4567#");expect("Incorrect PIN");
    type("0001#");expect("Locker 2 taken");wait5(255);
    take_one(3,"8901");
    take_one(1,"0123");
    puts("PASS four known PINs; after releasing #4 and #2, #2 reused and old PIN rejected");
    memcpy(backup,ee,sizeof ee);
    disconnected=1;boot();expect("EEPROM error");
    type("ST1234#");expect("EEPROM error");
    disconnected=0;
    CHECK(!memcmp(ee,backup,sizeof ee));
    boot();protect=1;type("S1111#1111#");expect("EEPROM error");protect=0;
    CHECK(!memcmp(ee,backup,sizeof ee));
    ee[0xc2]^=1;boot();expect("EEPROM error");
    puts("PASS I2C NACK, ignored write, corrupt CRC, without auto-formatting");
    printf("PASS emu8051, peak SP 0x%02X. No hardware connected.\n",peak_sp);
    return 0;
}
