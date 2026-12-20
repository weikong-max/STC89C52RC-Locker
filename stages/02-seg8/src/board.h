#ifndef SEG8_BOARD_H
#define SEG8_BOARD_H

#include <REG51.H>

/* STC89C52RC (PDIP40, 90C), STC-ISP 6T option OFF.
 * Verified PCB 60dc58c70ca13cde, see evidence/main_traces.csv.
 * This is a separate display fixture, not the locker application.
 *
 * WARNING: Original PCB has NO series resistors on U2.B0..B7.
 * Fit external series limiting on all 8 outputs BEFORE enabling U2.
 * H5 = 1:VCC  2:U2.19 /OE  3:GND; 1-2 isolates, 2-3 enables.
 * U2.1 DIR = VCC, A->B. RN1 is the P0 pull-up, not a limiter.
 * Keep the LCD unplugged. P1.0 (LCD E) is always low after init.
 *
 *      P0   SK1  U2 in->out  LED11/LED00 (FJ3461AH common cathode)
 * a    .0    39     2->18    11
 * b    .1    38     3->17     7
 * c    .2    37     4->16     4
 * d    .3    36     5->15     2
 * e    .4    35     6->14     1
 * f    .5    34     7->13    10
 * g    .6    33     8->12     5
 * dp   .7    32     9->11     3
 *
 * U3 SN74LS138: A=P1.1, B=P1.2, C=P1.3. /Y active low.
 * Left to right: LED11 digits 1..4, then LED00 digits 1..4.
 * /Y7 /Y6 /Y5 /Y4 /Y3 /Y2 /Y1 /Y0 = G11 G21 G31 G41 G10 G20 G30 G40.
 * P1.7..4 stay high (cabinet LEDs idle). P2 and P3 untouched.
 */
#define SEG_BUS         P0
#define SELECT_PORT     P1
#define OFF_CODE        0x00u
#define SELECT_FIXED    0xF0u
#define SELECT_BITS(y)  (SELECT_FIXED | ((y) << 1))
#define SELECT_TABLE    {SELECT_BITS(7u), SELECT_BITS(6u), SELECT_BITS(5u), SELECT_BITS(4u), \
                         SELECT_BITS(3u), SELECT_BITS(2u), SELECT_BITS(1u), SELECT_BITS(0u)}

#define XTAL_HZ         11059200UL
#define T0_DIVIDER      12UL
#define T0_RELOAD       0u
#define FRAME_HZ        450u
#if XTAL_HZ != T0_DIVIDER * (256UL - T0_RELOAD) * 8UL * FRAME_HZ
#error Recheck the oscillator, Timer 0 divider and display frame rate
#endif

#endif
