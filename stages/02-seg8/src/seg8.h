#ifndef SEG8_H
#define SEG8_H

typedef unsigned char u8;
typedef unsigned int u16;

#define SEG8_WIDTH 8u
#define SEG8_DP 0x80u

/* This module owns Timer 0, P0 and P1. One foreground producer.
 * Queue 8 masks in physical left-to-right order. Bit 0..7 = a..g,dp.
 * Return 0 if busy or duration is zero. On success the buffer is copied.
 * The display goes dark after the last queued frame expires. */
void seg8_init(void);
u8 seg8_queue(const u8 data *masks, u16 frames);
#endif
