#include "cabinet.h"

#define ALL 15u
#define LOCK_TICKS (180u * TICKS_SEC)
#define FAST (TICKS_SEC / 10u)
#define SLOW (TICKS_SEC / 2u)
#define NORMAL 0u
#define EMPTY 1u
#define LENGTH_ERR 2u
#define MISMATCH 3u
#define WRONG 4u
#define BAD_NUM 5u

u8 state, used, locker, changed, lights;
u16 freeze_ticks, pin_bcd;
static u16 first_pin;
static u8 digits, tries, empty_tries, message, message_time;
static u8 previous, stable, held, phase, fast_ticks, slow_ticks, slow_on;

static void goto_state(u8 next)
{
    state = next;
    digits = 0;
    pin_bcd = 0;
    message = NORMAL;
    changed = 1;
}

static void standby(void)
{
    first_pin = 0;
    tries = 0;
    empty_tries = 0;
    goto_state(IDLE);
}

void app_init(void)
{
    previous = RELEASED;
    stable = 0;
    held = 1; /* require stable release after boot */
    freeze_ticks = 0;
    slow_ticks = SLOW;
    slow_on = 1;
    standby();
    used = 0;
    if (!nv_load()) goto_state(FAULT);
    lights = used;
}

static void fail(u8 next, u8 why)
{
    first_pin = 0;
    if (why == EMPTY) ++empty_tries;
    else ++tries;
    if (tries >= 3 || empty_tries >= 3) {
        freeze_ticks = LOCK_TICKS;
        goto_state(LOCKED);
    } else {
        goto_state(next);
        message = why;
        message_time = TICKS_SEC;
    }
}

static void commit(void)
{
    /* Keep pin_bcd available for the storage transaction. */
    first_pin = 0;
    digits = 0;
    message = NORMAL;
    state = COMMIT;
    changed = 1;
    nv_begin();
}

static void accept_key(u8 k)
{
    if (state == IDLE) {
        if (k == SAVE_KEY && used != ALL) {
            empty_tries = 0;
            goto_state(FIRST);
        } else if (k == TAKE_KEY) {
            if (!used) fail(IDLE, EMPTY);
            else goto_state(NUMBER);
        }
        return;
    }
    if (k < 10) {
        /* Length saturates above 4. A fifth digit cannot wrap to valid. */
        if (digits < 4) pin_bcd = (u16)((pin_bcd << 4) | k);
        if (digits < 5) ++digits;
        message = NORMAL;
        changed = 1;
        return;
    }
    if (k != OK_KEY) return;
    if (state == NUMBER) {
        if (digits != 1 || pin_bcd < 1 || pin_bcd > 4 ||
            !(used & (1u << (pin_bcd - 1u)))) {
            fail(NUMBER, BAD_NUM);
            return;
        }
        locker = (u8)(pin_bcd - 1u);
        tries = 0;
        goto_state(PASSWORD);
    } else if (state == PASSWORD) {
        if (digits != 4) fail(PASSWORD, WRONG);
        else commit(); /* re-read the selected slot before comparing */
    } else if (digits != 4) {
        fail(FIRST, LENGTH_ERR);
    } else if (state == FIRST) {
        first_pin = pin_bcd;
        goto_state(REPEAT_PIN);
    } else if (first_pin != pin_bcd) {
        fail(FIRST, MISMATCH);
    } else {
        for (locker = 0; locker < 4; ++locker)
            if (!(used & (1u << locker))) break;
        commit();
    }
}

static void debounce(u8 raw, u8 blocked)
{
    if (raw != previous) {
        previous = raw;
        stable = 0;
    }
    if ((blocked && raw != RELEASED) || raw == MULTI) held = 1;
    if (stable < 5) {
        ++stable;
        if (stable == 5) { /* five 5ms samples span 20ms */
            if (raw == RELEASED) held = 0;
            else if (!held) {
                held = 1;
                if (!blocked && raw <= OK_KEY) accept_key(raw);
            }
        }
    }
}

void app_tick(u8 raw)
{
    u8 result, mask, blocked;
    blocked = (state >= LOCKED);
    if (!--slow_ticks) {
        slow_ticks = SLOW;
        slow_on ^= 1;
    }
    if (message && !--message_time) {
        message = NORMAL;
        changed = 1;
    }
    if (state == LOCKED) {
        if (!--freeze_ticks) standby();
        else if (freeze_ticks % TICKS_SEC == 0) changed = 1;
    } else if (state == COMMIT) {
        result = nv_step();
        if (result == NV_WRONG) fail(PASSWORD, WRONG);
        else if (result == NV_BAD) goto_state(FAULT);
        else if (result == NV_OK) {
            used ^= (u8)(1u << locker);
            goto_state(FLASH);
            phase = 0; /* dark lead-in separates slow light from flash 1 */
            fast_ticks = FAST;
        }
    } else if (state == FLASH && !--fast_ticks) {
        fast_ticks = FAST;
        if (++phase == 11) standby();
    }
    debounce(raw, blocked);
    lights = slow_on ? used : 0;
    if (state == FLASH) {
        mask = (u8)(1u << locker);
        lights &= (u8)~mask;
        if (phase & 1) lights |= mask;
    }
}

/* Each row is padded to 16 cells, always zero-terminated in ROM.
 * '#' inserts the locker number. PIN digits never reach the LCD. */
static char ROM lines[][17] = {
    "Welcome to use! ", "Store / Take    ",
    "All lockers full", "Take only       ",
    "Set 4-digit PIN ", "Repeat PIN      ",
    "Locker no. 1-4  ", "Locker # : PIN  ",
    "No locker in use", "Try Store       ",
    "Need 4 digits   ", "Set PIN again   ",
    "PINs differ     ", "Wrong PIN       ",
    "Enter PIN again ", "Invalid locker  ",
    "Operation failed", "Wait 000 seconds",
    "Please wait     ", "                ",
    "Use locker #    ", "Locker # opened ",
    "EEPROM error    ", "Check / restart ",
    "Input:      OK  ", "Too long! OK    "
};

u8 screen_char(u8 pos)
{
    u8 row, x, ch, seconds;
    x = pos & 15;
    if (message == EMPTY) row = 8;
    else if (message == LENGTH_ERR) row = 10;
    else if (message == MISMATCH) row = 12;
    else if (message == WRONG) row = 13;
    else if (message == BAD_NUM) row = 15;
    else if (state == IDLE) row = (used == ALL) ? 2 : 0;
    else if (state == LOCKED) row = 16;
    else if (state == COMMIT) row = 18;
    else if (state == FLASH) row = (used & (1u << locker)) ? 20 : 21;
    else if (state == FAULT) row = 22;
    else row = (u8)(3 + state);
    if (pos >= 16) {
        if (row == 12) row = 11;
        else if (row == 15) row = 6;
        else if (row == 20 || row == 21) row = 19;
        else if (row >= 4 && row <= 7) {
            if (digits > ((state == NUMBER) ? 1 : 4)) row = 25;
            else {
                row = 24;
                if (x >= 7 && x < 7 + digits)
                    return (state == NUMBER) ? (u8)('0' + pin_bcd) : '*';
            }
        } else ++row;
        if (row == 17 && x >= 5 && x <= 7) {
            seconds = (u8)((freeze_ticks + TICKS_SEC - 1u) / TICKS_SEC);
            if (x == 5) return (u8)('0' + seconds / 100);
            if (x == 6) seconds /= 10;
            return (u8)('0' + seconds % 10);
        }
    }
    ch = lines[row][x];
    return ch == '#' ? (u8)('1' + locker) : ch;
}
