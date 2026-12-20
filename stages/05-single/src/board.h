#ifndef LCD_KEY_BOARD_H
#define LCD_KEY_BOARD_H
#include <REG51.H>
/* Main 60dc58c70ca13cde, keypad a09bfa89891430a6. See evidence CSV tables.
 * LCD U1: 1 GND,2 VCC,3 R8 wiper,4 RS=SK1.10,5 RW=SK1.11,6 E=SK1.1,
 * 7..14 DB0..7 to SK1.39..32 (RN1 pullups),15 VCC,16 GND.
 * H5 pins 1-2 isolate the 74HC245. Do not attach UART to main board.
 * Test cable (external to both CAD files) in daughter H1 order:
 *    H1      1    2    3    4    5    6    7    8    9    10
 *    signal VCC   C4   C3   C2   C1   R4   R3   R2   R1   NC
 *    main H2 1   17   18   19   20   13   14   15   16    -
 *    SK1    40   24   23   22   21   28   27   26   25    -
 *    P2 bit  -    3    2    1    0    7    6    5    4    -
 * Never connect H1.10. Do not connect both H1 headers straight through.
 * No use of P3.6/7 or P1.5..7. Only LED0 = P1.4 (SK1.5), active low.
 * Physical rightmost lamp. Use the current limiting of the LED bench test.
 * Verify anode toward resistor and adequate series resistance before power.
 */
sbit LED0=P1^4;
#define LCD_BUS P0
sbit LCD_RS=P3^0;
sbit LCD_RW=P3^1;
sbit LCD_E=P1^0;
#define KEYS P2
#define RELEASE_ALL 0xFFu
#define ROW_LEVELS {0xEF,0xDF,0xBF,0x7F}
#define COLS 0x0Fu
#define XTAL_HZ 11059200UL
#define DIVIDER 12UL
#define TICK_DIV 18u
#if XTAL_HZ != DIVIDER * 256UL * TICK_DIV * 200UL
#error Expected 5 ms ticks for STC89C52RC 12T
#endif
#endif
