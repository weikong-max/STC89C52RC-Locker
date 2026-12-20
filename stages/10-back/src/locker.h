#ifndef LOCKER_H
#define LOCKER_H
#include "board.h"
#ifdef HOST_TEST
#define ROM const
#else
#define ROM code
#endif
typedef unsigned char u8;
typedef unsigned short u16;
#define STORE 10u
#define TAKE 11u
#define OK_KEY 12u
#define DELETE_KEY 13u /* SW14, row 4 column 2 */
#define BACK_KEY 14u /* SW15, row 4 column 3 */
#define BLOCKED 0xfeu
#define RELEASED 0xffu
#define FREEZE_TICKS (180u*TICK_HZ)
#define HALF_FLASH (TICK_HZ/10u)
#define DEBOUNCE 5u
#define ALL 15u

enum Mode { BOOT, IDLE, FIRST, REPEAT_PIN, NUMBER, UNLOCK, WRITING, OPENED, FROZEN, FAULT };
enum Notice { NONE, BAD_LEN, DIFFERENT, BAD_PIN, EMPTY, BAD_NUMBER };
extern u8 mode, occupied, selected, digits, notice, dirty;
extern u16 remaining;
extern u8 seconds_left, error_number;
extern u8 page[EE_PAGE_SIZE];

/* One complete 4-row scan. Set bits indicate closed keys in that row. */
extern u8 rows[4], entered[4];
u8 decode_matrix(void);
void locker_init(void);
void locker_tick(u8 raw);
u8 lamps(void);
char screen_char(u8 pos);

u16 crc16(void);
void admin_init(void);
u8 admin_boot(void);
u8 admin_tick(u8 raw,u8 key);
char admin_char(u8 pos);
extern u8 admin_ui;
void locker_reset_done(void);
/* Shared buffer. Only a verified pending undo may write at boot. */
u8 ee_read(u8 addr);
u8 ee_write_start(u8 addr);
u8 ee_ready(void);
#endif

