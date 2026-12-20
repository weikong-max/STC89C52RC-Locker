#include "led4.h"

/* Independent LED test. Timer 0 handles all timing. */
void main(void)
{
    led4_start();
    for (;;) { }
}
