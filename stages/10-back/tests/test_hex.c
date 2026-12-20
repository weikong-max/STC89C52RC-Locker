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
/* All credentials below are synthetic test inputs, never provisioned on hardware. */
static char alpha[9],beta[9],wrong[9];
static void image_file(const char *file) {
    memset(rom,0,sizeof rom);memset(seen,0,sizeof seen);
    load_hex(file);
}
static void hold_ok(void) {
    key=12;wait5(625);key=-1;wait5(15);
}
static void auth(const char *s) {
    hold_ok();expect("Admin PIN");
    type(s);
    CHECK(!strncmp(lcd+16,"********",strlen(s)));
    type("#");
}
static void choose(const char *pass) {
    auth(pass);expect("Box 1-4");
    type("1#");expect("Box 1 new PIN");
}
static void lock1(void) {
    type("T1#8888#8888#8888#");expect("Keys locked");
}
static void admin_tests(char **argv) {
    int i,w,last;
    unsigned long limit;
    byte snapshot[256],after[256];
    memset(ee,0x53,256);memset(ee+0xc0,255,48);
    for(i=0;i<8;i++) {
        alpha[i]=i==0?'0':'0'+rand()%10;
        beta[i]=i<6?'0'+rand()%10:0;
        wrong[i]='0'+(alpha[i]-'0'+1)%10;
    }
    image_file(argv[3]);boot();
    put("0123#0123#",0);put("4567#4567#",1);
    memcpy(snapshot,ee,256);
    image_file(argv[1]);boot();hold_ok();expect("Welcome");
    lock1();hold_ok();expect("Keys locked");
    CHECK(!memcmp(snapshot,ee,256));
    image_file(argv[2]);boot();expect("Set admin PIN");
    type(alpha);type("#3Y");expect("Set admin PIN");CHECK(lcd[16]=='_');
    type("001#");expect("Check new PIN");wait5(210);
    type(alpha);type("9#");expect("Check new PIN");wait5(210);
    type(alpha);type("#");type(wrong);type("#");expect("Check new PIN");wait5(210);
    CHECK(!memcmp(snapshot,ee,256));
    type("X8X");type(alpha);type("91XX");expect("Set admin PIN");CHECK(!strncmp(lcd+16,"********",8));
    type("#7X");type(alpha);type("#");expect("PIN set");
    CHECK(!memcmp(snapshot,ee,0xe0) && !memcmp(snapshot+0xe8,ee+0xe8,24));
    boot();expect("Setup stopped");w=programmed;type("ST#");CHECK(w==programmed);
    puts("PASS legacy upgrade, unconfigured admin disabled, masked enrollment, bad lengths, mismatch, re-enrollment refused");
    image_file(argv[1]);boot();expect("Welcome");memcpy(snapshot,ee,256);
    key=12;wait5(575);key=-1;wait5(20);expect("Welcome");
    lock1();limit=lock_start;
    type("ST#XY");expect("Keys locked");
    hold_ok();expect("Admin PIN");
    CHECK(lcd[31]=='s' && atoi(lcd+28)>170 && atoi(lcd+28)<180);
    type(wrong);type("#");expect("Access denied");wait5(210);expect("Keys locked");
    CHECK(atoi(lcd+21)<177 && atoi(lcd+21)>160 && limit==lock_start);
    hold_ok();type("S");expect("Keys locked");
    hold_ok();type("12Y");expect("Keys locked");
    auth(alpha);type("1#3141#5Y");expect("Box 1 new PIN");CHECK(lcd[16]=='_');
    type("2Y");expect("Box 1-4");type("Y");expect("Keys locked");
    CHECK(!memcmp(snapshot,ee,256));
    hold_ok();type("X");type(alpha);type("19X");CHECK(lcd[24]=='!');
    type("X");CHECK(lcd[24]==' ');type("#");expect("Box 1-4");
    type("2X3#");expect("Invalid box");
    type("1#");type("0012#0013#");expect("Check new PIN");wait5(210);
    expect("Keys locked");CHECK(!memcmp(snapshot,ee,256));
    auth(alpha);type("2X1#");expect("Box 1 new PIN");
    type("0017X2#");expect("Box 1 repeat");
    blink[0]=blink[1]=0;
    type("001204XX#");wait5(10);expect("Box PIN changed                 ");wait5(220);expect("Welcome");
    CHECK(blink[0]<=2 && blink[1]<=2 && !memcmp(snapshot,ee,0xc0) &&
          !memcmp(snapshot+0xc8,ee+0xc8,56) && ee[0xc1]==0xa5 &&
          !memcmp(ee+0xc2,"\0\0\1\2",4) && now-limit<160000000UL);
    memcpy(after,ee,256);
    boot();type("T1#0123#");expect("Incorrect PIN");
    type("0012#");expect("Locker 1 taken");wait5(240);take_one(2,"4567");
    puts("PASS #1 wrong x3, admin wrong/cancel remain locked, timer advancing, no opening, only #1 replaced, power cycle, old rejected, new accepted, #2 original accepted");
    memcpy(ee,after,256);image_file(argv[3]);boot();
    take_one(1,"0012");take_one(2,"4567");
    puts("PASS original rollback HEX reads new and unchanged PIN records");
    memcpy(ee,snapshot,256);image_file(argv[1]);boot();lock1();
    auth(alpha);type("0#");expect("Old admin PIN");type(wrong);type("#");
    expect("Access denied");wait5(215);expect("Keys locked");
    auth(alpha);type("0#");type(alpha);type("#");expect("New admin PIN");
    type(beta);type("#");type(alpha);type("#");expect("Check new PIN");wait5(210);
    CHECK(!memcmp(snapshot,ee,256));
    auth(alpha);type("0#2Y");expect("Box 1-4");
    type("0#");type(alpha);type("#4Y");expect("Old admin PIN");
    type("Y3X0#");type("9X");type(alpha);type("#");
    type(alpha);type("#4Y");expect("New admin PIN");CHECK(lcd[16]=='_');
    CHECK(!memcmp(snapshot,ee,256));
    type(beta);type("7X#");type("0X");type(beta);type("8X#");
    puts("PASS SW15 enrollment, login/menu/box reset back during freeze and admin rotation recheck");
    puts("PASS SW14 enrollment, admin login, menu, reset PIN both entries, old PIN and 6-digit PIN suffix clearing");
    wait5(10);expect("Admin updated                   ");wait5(220);expect("Keys locked");
    CHECK(!memcmp(snapshot,ee,0xe0) && !memcmp(snapshot+0xe8,ee+0xe8,24));
    boot();auth(alpha);expect("Access denied");wait5(215);
    auth(beta);expect("Box 1-4");type("S");expect("Welcome");
    for(i=1;i<=3;i++) {
        auth(wrong);expect(i==3?"Admin blocked":"Access denied");wait5(220);
        if(i==1){hold_ok();type("2Y");expect("Welcome");}
    }
    hold_ok();expect("Admin blocked");wait5(220);
    type("T1#");expect("Locker 1 PIN");type("0123#");expect("Locker 1 taken");wait5(36500);
    auth(beta);expect("Box 1-4");wait5(6100);expect("Welcome");
    puts("PASS PIN rotation requires old again, double entry, preserves freeze, persists, independent throttling across exit, cooldown and timeout");
    for(i=1;i<=4;i++) {
        memcpy(ee,snapshot,256);boot();lock1();choose(alpha);
        if(i<=3) damage_at=programmed+i;
        else deny_at=programmed+2;
        type("0012#0012#");wait5(230);expect("Keys locked");
        CHECK(!memcmp(snapshot,ee,256));
        boot();type("T1#0123#");expect("Locker 1 taken");wait5(230);
    }
    puts("PASS corrupted journal/target/commit and ignored target write preserve old PIN, occupancy and lock");
    memcpy(ee,snapshot,256);boot();lock1();choose(alpha);
    type("0012#0012");last=programmed;key=12;
    for(i=0;i<60 && programmed<last+2;i++)wait5(1);
    CHECK(programmed==last+2 && memcmp(snapshot,ee,256));
    /* Reset between target write and commit. */
    w=programmed;locker_power_loss=1;boot();locker_power_loss=0;
    CHECK(programmed>w && !memcmp(snapshot,ee,256));expect("Welcome");
    puts("PASS lost power before commit, old page restored before service");
    boot();lock1();choose(alpha);
    protect=1;type("0012#0012#");wait5(245);protect=0;
    expect("Keys locked");CHECK(!memcmp(snapshot,ee,256));
    choose(alpha);lose_bus_at=programmed+2;
    type("0012#0012#");wait5(70);expect("Restoring");
    disconnected=0;wait5(500);expect("Keys locked");
    CHECK(!memcmp(snapshot,ee,256));
    puts("PASS write protection and bus loss after target write, verified undo and continued ordinary freeze");
    auth(alpha);type("0#");type(alpha);type("#");
    type(beta);type("#");damage_at=programmed+2;
    type(beta);type("#");wait5(230);expect("Keys locked");
    CHECK(!memcmp(snapshot,ee,256));
    auth(alpha);type("S");expect("Keys locked");
    puts("PASS admin PIN write fault preserves old admin and ordinary freeze");
    boot();put("3000#3000#",2);put("4000#4000#",3);
    for(i=2;i<=4;i++) {
        char box[]="2#", take[]="T2#1020#";
        byte check[256];
        int j,base=0xc0+(i-1)*8;
        box[0]=take[1]=(char)('0'+i);
        memcpy(check,ee,256);
        auth(alpha);type(box);type("1020#1020#");wait5(10);expect("Box PIN changed                 ");wait5(215);
        expect("All lockers full");
        for(j=0;j<256;j++)if(j<base || j>=base+8)CHECK(check[j]==ee[j]);
        boot();type(take);CHECK(!strncmp(lcd+9,"taken",5));wait5(250);
        put("9000#9000#",i-1);
    }
    puts("PASS full standby admin entry, reset #2 #3 #4 individually without changing other pages");
    memcpy(ee,snapshot,256);
    boot();auth(alpha);type("0#");type(alpha);type("#");
    beta[6]='0';type(beta);type("#");type(beta);type("#");wait5(10);expect("Admin updated                   ");
    boot();auth(beta);expect("Box 1-4");type("S");
    puts("PASS 7-digit PIN works after reboot, plus 6/8-digit cases and leading zero");
    memcpy(ee,snapshot,256);
    boot();lock1();wait5(35100);hold_ok();expect("Admin PIN");
    wait5(450);type("S");expect("Welcome");
    puts("PASS ordinary lock expires while admin screen is active");
    memcpy(ee,snapshot,256);ee[0xe7]^=1;boot();hold_ok();expect("Welcome");
    ee[0xe8]=0x55;boot();hold_ok();expect("Welcome");
    memcpy(after,ee,256);image_file(argv[2]);boot();expect("Setup stopped");
    CHECK(!memcmp(ee,after,256));
    puts("PASS invalid admin/unknown area disables entry, no writes on setup refusal");
}

int main(int argc,char **argv) {
    byte backup[256];
    int n;
    CHECK(argc==4);
    load_hex(argv[1]);
    memset(ee,255,sizeof ee);
    memset(ee,0x53,0xc0);
    memset(ee+0xe0,0x78,32);
    boot();expect("Welcome");
    type("XYZ");expect("Welcome");
    {
        int w=programmed;
        type("SX0129Z");CHECK(!strncmp(lcd+16,"****",4));
        key=13;wait5(660);key=-1;wait5(15);
        CHECK(!strncmp(lcd+16,"***_",4));CHECK(programmed==w);
        type("3#0124X3#");expect("Locker 1 stored");wait5(250);
        type("T2X");CHECK(lcd[16]=='_');
        type("1#0128X3#");expect("Locker 1 taken");wait5(250);
        CHECK(programmed==w+2);
        puts("PASS HEX SW14 held 3.3s deletes one, SW16 ignored, store, confirm, number, unlock and EEPROM");
        memset(ee+0xc0,255,32);programmed=0;boot();
    }
    type("T");expect("No lockers used");CHECK(!strncmp(lcd+16,"Press STORE  1/3",16));
    type("T");expect("No lockers used");CHECK(!strncmp(lcd+16,"Press STORE  2/3",16));
    type("T");
    lockout("empty TAKE","Welcome");
    type("S12#1234#12#1234#4321#");
    lockout("store rounds","Welcome");
    put("0123#0123#",0);
    {
        int before=programmed;
        type("TY");expect("Welcome");
        type("S9876#54");expect("Repeat PIN");
        key=14;wait5(660);key=-1;wait5(15);
        expect("Set 4-digit PIN");CHECK(lcd[16]=='_');
        type("YT1#45Y");expect("Locker no. 1-4");CHECK(lcd[16]=='_');
        type("Y");expect("Welcome");CHECK(before==programmed);
        puts("PASS SW15 HEX TAKE -> idle -> STORE, hold one step, PIN -> ID -> idle; no EEPROM writes");
    }
    type("T1#1234#YYT1#123#Y1#01230#");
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
    admin_tests(argv);
    printf("PASS emu8051, peak SP 0x%02X. No hardware connected.\n",peak_sp);
    return 0;
}
