#ifndef CABINET_BOARD_H
#define CABINET_BOARD_H
/*
 * Project facts from main_pads.csv (PCB 60dc58c70ca13cde), 1-based.
 * SK1 is a socket. Port names assume the classic DIP40 8051 pinout.
 * Main H1 [1..20]: GND XTAL2 XTAL1 P37 P36 T1 T0 INT1 INT0 P31
 *                  P30 RST P17 P16 P15 P14 P13 P12 P11 P10
 * Main H2 [1..20]: VCC P00 P01 P02 P03 P04 P05 P06 P07 EA
 *                  ALE PSEN P27 P26 P25 P24 P23 P22 P21 P20
 * H2.10..16 = $1N30..36, SK1.31..25. Check EA high externally.
 * H3 = VCC VCC GND GND. H4 = VCC P00 P01 GND. H5 = VCC /OE GND.
 * U2.19 (/OE) must stay high for LCD use if 74HC245 is fitted.
 * Shared UART: H1.11 RXD, H1.10 TXD, H1.1 GND. No ISP ID or COM.
 * U1 [1..16]: GND VCC R8.2 RS RW E DB0..DB7 VCC GND.
 * CN1 [1..8]: GND GND GND GND SDA SCL GND VCC. R7/R6 pull up.
 * X1 between SK1.18/19. CAD XTAL1/2 labels reversed vs classic DIP.
 *
 * Keypad H1 [1..10] from keypad_pads.csv (PCB a09bfa89891430a6):
 * VCC C4 C3 C2 C1 R4 R3 R2 R1 NC. Column pull-ups to VCC.
 * No inter-board cable in either layout. ONLY the candidate below:
 *           keypad H1    main H2     SK1       port
 * ROW1..4   9,8,7,6      16..13      25..28    P2.4..7
 * COL1..4   5,4,3,2      20..17      21..24    P2.0..3
 * VCC       1            1           40        VCC
 * NC        10           open
 * LED0..3 pin 1 (symbol K) via R2..5 to VCC, pin 2 (A) to SK1.5..8.
 * No working ON level as drawn. User confirmed actual anodes
 * facing VCC via resistors. MCU sinks current (low on, high off).
 */
#if !defined(PROPOSED_P2_12T_LEDLOW)
#error Select the proposed P2 harness and clock profile explicitly.
#endif
#define FOSC_HZ 11059200UL
#define TIMER_T 12UL
#define T0_RELOAD 0u
#define TICKS_SEC 200u
#define IRQ_PER_TICK 18u
#if FOSC_HZ != TIMER_T * (256UL-T0_RELOAD) * TICKS_SEC * IRQ_PER_TICK
#error Check crystal and timer clock
#endif
#define ROW1 0x10u
#define ROW2 0x20u
#define ROW3 0x40u
#define ROW4 0x80u
#define COL1 0x01u
#define COL2 0x02u
#define COL3 0x04u
#define COL4 0x08u
#define COLS (COL1|COL2|COL3|COL4)
#define LED_ON 0u
#define LED_OFF 1u
#define NVM_FIRST 0xC0u
#define EEPROM_W 0xA0u
#define EEPROM_R 0xA1u
#ifndef HOST_TEST
#include <REG51.H>
#define MATRIX P2
#define LCD_DATA P0
sbit LCD_RS = P3^0; /* SK1.10, RXD */
sbit LCD_RW = P3^1; /* SK1.11, TXD */
sbit LCD_E  = P1^0; /* SK1.1 */
sbit EE_SDA = P3^7; /* SK1.17 */
sbit EE_SCL = P3^6; /* SK1.16 */
sbit LED0 = P1^4;
sbit LED1 = P1^5;
sbit LED2 = P1^6;
sbit LED3 = P1^7;
#endif
#endif
