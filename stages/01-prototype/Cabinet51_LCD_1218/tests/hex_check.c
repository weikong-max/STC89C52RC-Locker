/* Offline, limited instruction-level check for the exact Keil HEX.
 * Register bank 0 only, no MOVX, ideal wires and instantaneous EEPROM.
 * This is a test fixture, not a general-purpose or cycle-certified CPU.
 * Instruction reference: https://www.keil.com/support/man/docs/is51/is51_instructions.asp
 */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char Byte;
static Byte rom[4096], loaded[4096], ram[256], nv[256], lcd[33];
static unsigned pc, spmax, cycles, irq, key, irq_count, rises, writes;
static int active, reading, bitn, byte_n, sda_in, cell;
static Byte shift, address;
#define A ram[0xe0]
#define B ram[0xf0]
#define PSW ram[0xd0]
#define SP ram[0x81]
#define DP ((ram[0x83]<<8)|ram[0x82])
#define CY (PSW>>7)
#define CHECK(t) do { if(!(t)){fprintf(stderr, "FAIL hex_check:%d %s PC=%04X LCD=[%s]\n",__LINE__, #t,pc,lcd); exit(1);} } while(0)
static void cy(unsigned x) { PSW=(Byte)((PSW & 127) | (x?128:0)); }

static void load_hex(const char *path)
{
    char line[600];
    FILE *f=fopen(path,"r");
    unsigned count=0, high=0, end=0, n=0;
    CHECK(f);
    while (fgets(line,sizeof line,f)) {
        Byte rec[260];
        unsigned i=0, sum=0, addr;
        CHECK(line[0]==':' && !end);
        while (i<260 && line[1+2*i] && line[1+2*i]!='\n') {
            unsigned x;
            CHECK(sscanf(line+1+2*i,"%2x",&x)==1);
            rec[i++]=(Byte)x;
            sum+=x;
        }
        CHECK(i>=5 && rec[0]+5u==i && !(sum&255));
        ++n;
        addr=256u*rec[1]+rec[2];
        if (rec[3]==1) { CHECK(!rec[0]); end=1; continue; }
        CHECK(rec[3]==0);
        for(i=0;i<rec[0];++i,++addr) {
            CHECK(addr<sizeof rom && !loaded[addr]);
            loaded[addr]=1;
            rom[addr]=rec[i+4];
            if(addr>high) high=addr;
            ++count;
        }
    }
    fclose(f);
    CHECK(end && rom[0]==2 && rom[11]==2);
    printf("PASS Intel HEX: %u records, %u unique bytes, high 0x%04X, checksums/EOF/reset/T0 vectors\n",n,count,high);
}

static void i2c(Byte was, Byte now)
{
    int scl=now&64, sda=now&128;
    if (scl && (was&64) && ((was^now)&128)) {
        active = !sda;
        if (!active && !reading && byte_n>2) {
            CHECK(byte_n==10);
            ++writes;
        }
        byte_n=bitn=reading=shift=0;
        sda_in=1;
    } else if (active && scl && !(was&64)) {
        if(bitn<8) {
            if(reading) sda_in=(nv[address]>>(7-bitn))&1;
            else shift=(Byte)(shift*2+(sda!=0));
            ++bitn;
        } else {
            if(reading) {
                CHECK((sda!=0)==(byte_n==8));
                ++address;
            } else {
                sda_in=0;
                if(!byte_n) { CHECK(shift==0xa0 || shift==0xa1); reading=shift&1; }
                else if(byte_n==1) {address=shift; CHECK(address>=0xc0 && !(address&7));}
                else nv[address++]=shift;
            }
            bitn=shift=0;
            ++byte_n;
        }
    } else if(!scl) sda_in=1;
}
static Byte rd(unsigned d)
{
    if (d==0xb0 && !sda_in) return ram[d]&127;
    if (d==0xa0 && key<16 && !(ram[d] & (16u<<(key/4))))
        return (Byte)(ram[d]&~(1u<<(key%4)));
    return ram[d];
}
static void wr(unsigned d,Byte v)
{
    Byte old=ram[d];
    ram[d]=v;
    if(d==0xb0) i2c(old,v);
    if(d==0x90) {
        if ((old&16) && !(v&16)) ++rises;
        if((old&1) && !(v&1) && !(ram[0xb0]&2)) {
            Byte bus=ram[0x80];
            if(!(ram[0xb0]&1)) {
                if(bus==1) memset(lcd,' ',32);
                if(bus==128) cell=0;
                if(bus==192) cell=16;
            } else {
                CHECK(cell>=0 && cell<32 && bus>=32 && bus<127);
                lcd[cell++]=bus;
            }
        }
    }
}
static unsigned bitaddr(unsigned b) {return b>=128 ? b&248 : 32+b/8;}
static unsigned getbit(unsigned b) {return (rd(bitaddr(b))>>(b&7))&1;}
static void putbit(unsigned b,unsigned v)
{
    unsigned d=bitaddr(b),m=1u<<(b&7);
    wr(d,(Byte)((ram[d]&~m)|(v?m:0)));
}
static Byte fetch(void) {CHECK(pc<4096 && loaded[pc]);return rom[pc++];}
static void push(Byte v) {CHECK(SP<127); ++SP; ram[SP]=v; if(SP>spmax)spmax=SP;}
static void call(unsigned target) {push((Byte)pc);push((Byte)(pc>>8));pc=target;}
static void rel(int yes) {int r=(signed char)fetch(); if(yes)pc=(unsigned)((int)pc+r);}
static Byte rhs(unsigned op)
{
    if ((op&15)==4) return fetch();
    if ((op&15)==5) return rd(fetch());
    if ((op&15)<8) return ram[ram[op&1]];
    return ram[op&7];
}
static unsigned execute(void)
{
    unsigned op=fetch(), r=op&7, x, y;
    Byte d, tmp;
    if((op&31)==1 || (op&31)==17) {
        d=fetch(); x=(pc&0xf800)|((op&224)<<3)|d;
        if(op&16) call(x); else pc=x;
        return 2;
    }
    if((op&15)>=8) {
        switch(op>>4) {
        case 0: ++ram[r]; return 1;
        case 1: --ram[r]; return 1;
        case 7: ram[r]=fetch(); return 1;
        case 8: wr(fetch(),ram[r]); return 2;
        case 10: ram[r]=rd(fetch()); return 2;
        case 11: d=fetch(); cy(ram[r]<d); rel(ram[r]!=d); return 2;
        case 12: tmp=A; A=ram[r];ram[r]=tmp;return 1;
        case 13: rel(--ram[r]!=0); return 2;
        case 14: A=ram[r]; return 1;
        case 15: ram[r]=A;return 1;
        }
    }
    if((op&15)>=4) {
        switch(op>>4) {
        case 2: case 3: x=A+rhs(op)+((op&16)?CY:0); cy(x>255); A=(Byte)x; return 1;
        case 4: A|=rhs(op); return 1;
        case 5: A&=rhs(op); return 1;
        case 6: A^=rhs(op); return 1;
        case 9: x=rhs(op)+CY;cy(A<x);A=(Byte)(A-x);return 1;
        }
    }
    switch(op) {
    case 0: return 1;
    case 2: case 0x12: x=fetch();y=fetch();if(op==2)pc=x*256+y;else call(x*256+y);return 2;
    case 3: A=(Byte)((A>>1)|(A<<7));return 1;
    case 4: ++A;return 1;
    case 5: d=fetch();++ram[d];return 1;
    case 6: case 7: ++ram[ram[r&1]];return 1;
    case 0x16: case 0x17: --ram[ram[r&1]];return 1;
    case 0x10: d=fetch();x=getbit(d);if(x)putbit(d,0);rel(x);return 2;
    case 0x13: x=CY;cy(A&1);A=(Byte)((A>>1)|(x<<7));return 1;
    case 0x14: --A;return 1;
    case 0x15: d=fetch();--ram[d];return 1;
    case 0x20: rel(getbit(fetch()));return 2;
    case 0x22: case 0x32: pc=256u*ram[SP--];pc+=ram[SP--];if(op==0x32)irq=0;return 2;
    case 0x23: A=(Byte)((A<<1)|(A>>7));return 1;
    case 0x30: rel(!getbit(fetch()));return 2;
    case 0x33: x=CY;cy(A&128);A=(Byte)((A<<1)|x);return 1;
    case 0x40: rel(CY);return 2;
    case 0x42: d=fetch();wr(d,ram[d]|A);return 1;
    case 0x43: d=fetch();wr(d,ram[d]|fetch());return 2;
    case 0x50: rel(!CY);return 2;
    case 0x52: d=fetch();wr(d,ram[d]&A);return 1;
    case 0x53: d=fetch();wr(d,ram[d]&fetch());return 2;
    case 0x60: rel(!A);return 2;
    case 0x62: d=fetch();wr(d,ram[d]^A);return 1;
    case 0x63: d=fetch();wr(d,ram[d]^fetch());return 2;
    case 0x70: rel(A!=0);return 2;
    case 0x73: pc=DP+A;return 2;
    case 0x74: A=fetch();return 1;
    case 0x75: d=fetch();wr(d,fetch());return 2;
    case 0x76: case 0x77: ram[ram[r&1]]=fetch();return 1;
    case 0x80: rel(1);return 2;
    case 0x84: CHECK(B); tmp=A; A/=B; B=tmp%B; PSW&=0x7b;return 4;
    case 0x85: tmp=rd(fetch());wr(fetch(),tmp);return 2;
    case 0x86: case 0x87: wr(fetch(),ram[ram[r&1]]);return 2;
    case 0x90: ram[0x83]=fetch();ram[0x82]=fetch();return 2;
    case 0x92: putbit(fetch(),CY);return 2;
    case 0x93: CHECK(DP+A<4096);A=rom[DP+A];return 2;
    case 0xa2: cy(getbit(fetch()));return 2;
    case 0xa3: if(!++ram[0x82])++ram[0x83];return 2;
    case 0xa4: x=A*B;A=(Byte)x;B=(Byte)(x>>8);cy(0);putbit(0xd2,B);return 4;
    case 0xa6:case 0xa7: ram[ram[r&1]]=rd(fetch());return 2;
    case 0xb2: d=fetch();putbit(d,!getbit(d));return 1;
    case 0xb3: cy(!CY);return 1;
    case 0xb4:case 0xb5:d=fetch();if(op==0xb5)d=rd(d);cy(A<d);rel(A!=d);return 2;
    case 0xc0: push(rd(fetch()));return 2;
    case 0xc2: putbit(fetch(),0);return 1;
    case 0xc3: cy(0);return 1;
    case 0xc4: A=(Byte)((A<<4)|(A>>4));return 1;
    case 0xc5: d=fetch();tmp=rd(d);wr(d,A);A=tmp;return 1;
    case 0xd0: d=fetch();wr(d,ram[SP--]);return 2;
    case 0xd2: putbit(fetch(),1);return 1;
    case 0xd3: cy(1);return 1;
    case 0xd5: d=fetch();rel(--ram[d]!=0);return 2;
    case 0xe4: A=0;return 1;
    case 0xe5: A=rd(fetch());return 1;
    case 0xe6:case 0xe7: A=ram[ram[r&1]];return 1;
    case 0xf4: A=~A;return 1;
    case 0xf5: wr(fetch(),A);return 1;
    case 0xf6:case 0xf7: ram[ram[r&1]]=A;return 1;
    default:fprintf(stderr,"Unmodelled opcode %02X at %04X\n",op,pc-1);exit(2);
    }
}
static void advance(unsigned ms)
{
    unsigned until=cycles+ms*4608u/5u;
    while(cycles<until) {
        unsigned n=execute();
        if(ram[0x88]&16) {
            unsigned t=ram[0x8a]+n;
            if(t>=256) {
                CHECK((ram[0x89]&15)==2 && !ram[0x8c] && !irq && (ram[0xa8]&130)==130);
                call(11); ++irq_count; irq=1; n+=2; t+=2;
            }
            ram[0x8a]=(Byte)t;
        }
        cycles+=n;
    }
}
static void expect(const char *msg)
{
    printf("%9u ms [%.16s][%.16s]  P1=%02X\n",cycles*5u/4608u,lcd,lcd+16,ram[0x90]);
    CHECK(strstr((char*)lcd,msg));
}
static void reset_cpu(void)
{
    memset(ram,0,sizeof ram); ram[0x80]=ram[0x90]=ram[0xa0]=ram[0xb0]=255;
    SP=7; pc=irq=cycles=irq_count=active=0; sda_in=1;key=17;
    memset(lcd,' ',32); advance(300);expect("Welcome");
}
static void type_keys(const char *s)
{
    while(*s) {
        char ch=*s++;
        key=ch=='S'?10:ch=='T'?11:ch=='#'?12:(unsigned)(ch-'0');
        advance(40);key=17;advance(45);
    }
}
int main(int argc,char **argv)
{
    unsigned before;
    CHECK(argc==2);
    load_hex(argv[1]);
    memset(nv,255,sizeof nv);
    reset_cpu();
    CHECK(!writes);
    type_keys("S0012");expect("****");
    type_keys("#");expect("Repeat");
    rises=0;
    type_keys("0012#");expect("Use locker 1");
    advance(1000); CHECK(rises==5 && writes==1);
    advance(300);expect("Welcome");
    reset_cpu(); CHECK(writes==1 && !(ram[0x90]&16));
    type_keys("T1#");expect("Locker 1");
    type_keys("1111#");expect("Wrong PIN");
    type_keys("001");rises=0;
    type_keys("2#");expect("Locker 1 opened");
    advance(1300); CHECK(rises==5 && writes==3 && (ram[0x90]&16));
    reset_cpu();
    type_keys("TTT");expect("180 seconds");
    before=irq_count;
    advance(179000);expect("001 seconds");
    advance(1000);expect("Welcome");
    CHECK(irq_count-before==648000 && writes==3);
    printf("PASS HEX execution: GPIO matrix, LCD, I2C, store+take, two resets, LED x5, 648000 T0 interrupts in 180 s, peak SP 0x%02X.\n",spmax);
    return 0;
}
