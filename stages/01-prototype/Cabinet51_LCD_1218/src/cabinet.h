#ifndef CABINET_H
#define CABINET_H
#include "board.h"
typedef unsigned char u8;
typedef unsigned short u16;
#ifdef HOST_TEST
#define ROM const
#else
#define ROM code
#endif

/* Raw positions 0..15 are SW1..16 in PCB order. */
#define SAVE_KEY 10u
#define TAKE_KEY 11u
#define OK_KEY   12u
#define MULTI    16u
#define RELEASED 17u
#define IDLE 0u
#define FIRST 1u
#define REPEAT_PIN 2u
#define NUMBER 3u
#define PASSWORD 4u
#define LOCKED 5u
#define COMMIT 6u
#define FLASH 7u
#define FAULT 8u

extern u8 state, used, locker, changed, lights;
extern u16 freeze_ticks;
extern u8 page_buf[8];
extern u16 pin_bcd;
void app_init(void);
void app_tick(u8 raw);
u8 screen_char(u8 pos);
u8 scan_matrix(void);
u8 read_row(u8 drive);
u8 nv_load(void);
void nv_begin(void);
#define NV_WAIT 0u
#define NV_OK 1u
#define NV_BAD 2u
#define NV_WRONG 3u
u8 nv_step(void);
u8 ee_read(u8 address);
u8 ee_write(u8 address);
u8 ee_ready(void);
#endif
