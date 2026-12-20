#ifndef LOCKER_H
#define LOCKER_H
#include "keypad.h"
void locker_init(void);
/* Called every 5 ms. A true return requests a refresh. */
u8 locker_step(u8 key);
u8 lamp_on(void);
u8 locker_cell(u8 p);
#endif
