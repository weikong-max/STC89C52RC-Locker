#ifndef BOARD_H
#define BOARD_H
/* Source: evidence/{main,keys}_{pcb,traces,symbols}.csv, inputs.sha256.
 * PCB1 60dc58c70ca13cde, SK1 DIP40 + STC89C52RC 40I (90C).
 * H1 pins 1..10: GND, XTAL2, XTAL1, P37, P36, T1, T0, INT1, INT0, P31.
 *         11..20: P30, RST, P17, P16, P15, P14, P13, P12, P11, P10.
 * H2 pins 1..10: VCC, P00..P07, SK1.31 (90C: P4.6, leave open).
 *         11..20: SK1.30 ALE, SK1.29 P4.4, P27..P20. P27..24 = $1N33..36.
 * H3: VCC,VCC,GND,GND. H4: VCC,P00,P01,GND (NOT UART).
 * H5: VCC,74HC245 /OE,GND. Verify high /OE before using P0 for LCD.
 * UART candidates: H1.11/SK1.10 RXD, H1.10/SK1.11 TXD, H1.1 GND.
 * Shared with LCD RS and RW. No dedicated STC port proven.
 * X1 value 11.0592MHz, C1/C2 22pF. PCB net names XTAL1 at SK1.18
 * and XTAL2 at .19 are opposite classic DIP40 pin function names.
 * U1 pins 1..6 GND,VCC,R8.2,RS,RW,E; 7..14 P00..07; 15 VCC,16 GND.
 * CN1: 1..4 GND, 5 SDA, 6 SCL, 7 WP=GND, 8 VCC. R6/R7 10k.
 */
#define BOARD_XTAL_HZ 11059200UL
#define EE_WRITE_ADDR 0xA0u
#define EE_READ_ADDR  0xA1u
#define EE_BASE       0xC0u
/* C0..DF unchanged. E0 admin record, E8 single transaction undo. */
#define EE_ADMIN 0xE0u
#define EE_UNDO  0xE8u
#define EE_PAGE_SIZE  8u

/* PCB1 a09bfa89891430a6 (keys), H1 pins 1..10:
 * VCC,COL4,COL3,COL2,COL1,ROW4,ROW3,ROW2,ROW1,NC. R1..4 10k to VCC.
 * No harness in CAD. The explicitly named board configuration
 * below follows the tested single-locker wiring. Do not use a straight ribbon.
 *
 * Tested harness      keys H1    main H2     SK1      8051
 * ROW1..4               9..6       16..13    25..28   P2.4..7 (drive)
 * COL1..4               5..2       20..17    21..24   P2.0..3 (sense)
 * VCC                   1          1         40       VCC
 * NC                   10          -         -        leave open
 *
 * Front view, right to left #1..4. Use separate series limiting per LED.
 * LED0..3.2 = P14..P17 = SK1.5..8. LED0..3.1 via R2..5 to VCC.
 * Symbol says pin 1 K, 2 A: cannot light as drawn. This profile
 * ONLY applies if actual anodes face R2..5, cathodes face MCU.
 * Then 0 = lit, 1 = dark. Never infer polarity from the names alone.
 */
#if !defined(BOARD_P2_LOW_12T) && !defined(HOST_TEST)
#error Use the board profile from locker4_admin.uvproj
#endif
#define ROW1_MASK 0x10u
#define ROW2_MASK 0x20u
#define ROW3_MASK 0x40u
#define ROW4_MASK 0x80u
#define COL1_MASK 0x01u
#define COL2_MASK 0x02u
#define COL3_MASK 0x04u
#define COL4_MASK 0x08u
#define COL_MASK  (COL1_MASK|COL2_MASK|COL3_MASK|COL4_MASK)
#define LED_OFF_LEVEL 1
#define LED_ON_LEVEL  0
#define TIMER_DIVIDER 12UL
#define T0_RELOAD 0u
#define TICK_HZ 200u
#define OVERFLOWS 18u
#if BOARD_XTAL_HZ != TIMER_DIVIDER * (256UL - T0_RELOAD) * OVERFLOWS * TICK_HZ
#error Timer frequency mismatch
#endif

#ifndef HOST_TEST
#include <REG51.H>
#define KEY_PORT P2
#define LCD_BUS P0
sbit LCD_RS = P3^0;
sbit LCD_RW = P3^1;
sbit LCD_EN = P1^0;
sbit I2C_SCL = P3^6;
sbit I2C_SDA = P3^7;
sbit LAMP1 = P1^4;
sbit LAMP2 = P1^5;
sbit LAMP3 = P1^6;
sbit LAMP4 = P1^7;
#endif
#endif
