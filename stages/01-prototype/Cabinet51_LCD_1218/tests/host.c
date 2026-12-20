/* Desktop harness. Only the GPIO input and EEPROM transport are fakes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cabinet.h"

#define CHECK(x) do { if (!(x)) { \
    fprintf(stderr, "FAIL host.c:%d %s state=%d used=%u left=%u\n", \
            __LINE__, #x, state, used, freeze_ticks); exit(1); } } while (0)
static u8 mem[256], busy, offline, ignore_write, no_ack;
static unsigned int pressed, writes, screens, locks;
static u8 display[33];

u8 ee_read(u8 addr)
{
    CHECK(addr >= 0xC0 && !(addr & 7));
    if (offline || busy) return 0;
    memcpy(page_buf, mem + addr, 8);
    return 1;
}

u8 ee_write(u8 addr)
{
    CHECK(addr >= 0xC0 && !(addr & 7));
    if (offline || busy) return 0;
    if (!ignore_write) memcpy(mem + addr, page_buf, 8);
    ++writes;
    busy = 1;
    return 1;
}

u8 ee_ready(void)
{
    if (no_ack) return 0;
    if (!busy) return 1;
    --busy;
    return 0;
}

/* Independent electrical model of the wiring in the hookup table. */
u8 read_row(u8 drive)
{
    unsigned int row;
    for (row = 0; row < 4; ++row)
        if ((u8)(drive ^ 255u) == (16u << row))
            return (u8)((pressed >> (4 * row)) & 15);
    CHECK(0);
    return 0;
}
static void render(void)
{
    unsigned int j;
    if (!changed) return;
    for (j = 0; j < 32; ++j) {
        display[j] = screen_char((u8)j);
        CHECK(display[j] >= 32 && display[j] <= 126);
    }
    display[32] = 0;
    changed = 0;
    ++screens;
}
static void has(const char *txt)
{
    render();
    CHECK(strstr((char *)display, txt) != NULL);
}
static void step(unsigned int bits)
{
    u8 old = state;
    pressed = bits;
    app_tick(scan_matrix());
    if (old != LOCKED && state == LOCKED) {
        ++locks;
        CHECK(freeze_ticks == 36000u);
    }
    render();
}
static void run(unsigned int n, unsigned int bits)
{
    while (n--) step(bits);
}
static void press(unsigned int k)
{
    run(5, 1u << k);
    run(10, 0);
}
static void keys(const char *s)
{
    while (*s) {
        char ch = *s++;
        if (ch == 'S') press(10);
        else if (ch == 'T') press(11);
        else if (ch == '#') press(12);
        else { CHECK(ch >= '0' && ch <= '9'); press((unsigned)(ch - '0')); }
    }
}
static void reboot(void)
{
    unsigned int before = writes;
    busy = 0;
    app_init();
    run(6, 0);
    CHECK(writes == before);
}
static void fresh(void)
{
    memset(mem, 255, sizeof mem);
    ignore_write = offline = no_ack = 0;
    reboot();
    CHECK(state == IDLE && !used && !lights);
    has("Welcome");
}
static void flash_check(unsigned int index, unsigned int after)
{
    unsigned int mask = 1u << index, count = 0, last = 0, on_ticks = 0, n = 0;
    CHECK(state == FLASH && locker == index && used == after);
    CHECK(!(lights & mask));
    while (state == FLASH && ++n < 230) {
        if (lights & mask) { if (!last) ++count; ++on_ticks; }
        last = lights & mask;
        step(0);
    }
    CHECK(state == IDLE && count == 5 && on_ticks == 100);
    last = lights & mask;
    run(100, 0);
    CHECK((last ^ (lights & mask)) == (after & mask));
    if (!(after & mask)) CHECK(!(lights & mask));
}
static void frozen(void)
{
    u8 snapshot[256];
    unsigned int j, remain = freeze_ticks, old_locks = locks;
    CHECK(state == LOCKED && remain <= 36000 && remain > 35900);
    memcpy(snapshot, mem, 256);
    has("180 seconds");
    for (j = 0; j < 16; ++j) press(j);
    CHECK(freeze_ticks == remain - 16 * 15);
    run(freeze_ticks - 6u, 0);
    has("001 seconds");
    run(5, 1u << 11);
    CHECK(state == LOCKED && freeze_ticks == 1);
    step(1u << 11);
    CHECK(state == IDLE && freeze_ticks == 0);
    run(100, 1u << 11);
    CHECK(state == IDLE && locks == old_locks);
    CHECK(memcmp(snapshot, mem, 256) == 0);
    run(6, 0);
    if (used == 15) has("All lockers full"); else has("Welcome");
}
static void test_keys(void)
{
    unsigned int k;
    fresh();
    for (k = 0; k < 16; ++k) {
        pressed = 1u << k;
        CHECK(scan_matrix() == k);
        printf("SW%02u R%u C%u -> %s\n",k+1,k/4+1,k%4+1,
            k<10 ? (const char *[]){"0","1","2","3","4","5","6","7","8","9"}[k] :
            k==10 ? "Store" : k==11 ? "Take" : k==12 ? "OK" : "ignored");
    }
    run(3, 1u<<10); run(3, 0); run(4, 1u<<10); run(5, 0);
    CHECK(state == IDLE);
    run(8, (1u<<10)|1u); run(8, 1u<<10); run(6,0);
    CHECK(state == IDLE);
    keys("S");
    for (k=13; k<=15; ++k) press(k);
    run(250, 1u<<0);
    run(3, 0); run(5, 1u<<0); run(6, 0);
    keys("012");
    has("****");
    CHECK(strstr((char *)display,"0012") == NULL);
    keys("#0012#");
    flash_check(0,1);
    puts("PASS 16 positions, ignored keys, bounce, hold, chord, masked 0012");
}
static void test_store(void)
{
    u8 image[256];
    fresh();
    keys("S0012#0012#"); flash_check(0,1);
    keys("S0000#0000#"); flash_check(1,3);
    keys("S9876#9876#"); flash_check(2,7);
    keys("S5432#5432#"); flash_check(3,15);
    has("All lockers full");
    memcpy(image,mem,256);
    keys("SSS"); CHECK(state == IDLE && !memcmp(image,mem,256));
    reboot(); CHECK(used == 15 && lights == 15); run(100,0); CHECK(!lights);
    keys("T2#0000#"); flash_check(1,13);
    CHECK(!memcmp(mem+0xD0,"\xff\xff\xff\xff\xff\xff\xff\xff",8));
    CHECK(mem[0xDB] == 0 && mem[0xDC] == 0);
    keys("T4#5432#"); flash_check(3,5);
    keys("S0109#0109#"); flash_check(1,7);
    reboot(); CHECK(used == 7);
    keys("T1#12#"); CHECK(state == PASSWORD && locker == 0);
    keys("0012#"); flash_check(0,6);
    keys("T2#0109#"); flash_check(1,4);
    keys("T3#9876#"); flash_check(2,0);
    reboot(); CHECK(used == 0 && !lights);
    puts("PASS fill 1..4, full inhibits Store, Take, minimum free 2 of 2/4, reboot + original PIN, scrub");
}
static void test_errors(void)
{
    fresh();
    keys("TT"); CHECK(state == IDLE); has("No locker");
    keys("S1#"); CHECK(state == FIRST); has("Need 4 digits");
    keys("1234#12345#"); CHECK(state == FIRST); has("Need 4 digits");
    keys("1234#1235#"); frozen();
    keys("TTT"); frozen();
    keys("S12345#"); CHECK(state == FIRST);
    keys("0001#0002#"); CHECK(state == FIRST); has("PINs differ");
    keys("0001#0001#"); flash_check(0,1);
    keys("T0#"); CHECK(state == NUMBER);
    keys("2#"); CHECK(state == NUMBER); has("Invalid locker");
    keys("01#"); frozen();
    keys("T#9#1#"); CHECK(state == PASSWORD);
    keys("1111#"); CHECK(state == PASSWORD && locker == 0); has("Wrong PIN");
    keys("00010#"); CHECK(state == PASSWORD && locker == 0);
    keys("#"); frozen();
    keys("S2222#2222#"); flash_check(1,3);
    keys("S3333#3333#"); flash_check(2,7);
    keys("S4444#4444#"); flash_check(3,15);
    keys("T4#0001#"); CHECK(state == PASSWORD && locker == 3);
    keys("444#9999#"); frozen();
    keys("T4#4444#"); flash_check(3,7);
    CHECK(locks == 5);
    puts("PASS four independent lock causes, full/normal return, 5 x 36000 ticks, held through expiry");
}
static void test_nvm(void)
{
    unsigned int j, before;
    fresh();
    offline = 1; reboot(); CHECK(state == FAULT);
    fresh(); mem[0xE1]=23; reboot(); CHECK(state == FAULT);
    fresh(); ignore_write = 1; keys("S3333#3333#"); CHECK(state == FAULT && !used);
    fresh(); no_ack = 1; keys("S4444#4444#"); CHECK(state == FAULT && !used);
    fresh(); keys("S1357#1357#"); flash_check(0,1);
    before = writes;
    keys("T1#2468#"); CHECK(state == PASSWORD && writes == before);
    mem[0xC3] ^= 1; keys("1357#"); CHECK(state == FAULT && writes == before);
    reboot(); CHECK(state == FAULT);
    fresh(); keys("S7890#7890#"); flash_check(0,1);
    keys("T1#7890"); run(5,1u<<12); run(2,0); /* before new page */
    CHECK(state == COMMIT); reboot(); CHECK(used == 1);
    keys("T1#7890"); run(5,1u<<12); run(5,0); /* after verified tombstone */
    CHECK(state == COMMIT); reboot(); CHECK(state == IDLE && !used);
    for (j=0; j<130; ++j) {
        keys("S0999#0999#"); flash_check(0,1); reboot();
        keys("T1#0999#"); flash_check(0,0); reboot();
    }
    for (j=0; j<192; ++j) CHECK(mem[j]==255);
    puts("PASS NACK, timeout, write-protect, CRC, foreign data, commit boundaries, counter rollover, 0x00..BF untouched");
}
int main(void)
{
    test_keys();
    test_store();
    test_errors();
    test_nvm();
    printf("ALL PASS: %u LCD 16x2 frames, %u freezes; simulated I/O only.\n", screens, locks);
    return 0;
}
