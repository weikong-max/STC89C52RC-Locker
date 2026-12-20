#ifndef SEG8_H
#define SEG8_H
typedef unsigned char u8;
#define SEG8_WIDTH 8u
#define STABLE_TICKS 10u
extern u8 points[SEG8_WIDTH];
void score_reset(void);
u8 score_sample(u8 key);
#ifndef HOST_TEST
extern volatile u8 frame;
void seg8_init(void);
u8 seg8_publish(void);
#endif
#endif
