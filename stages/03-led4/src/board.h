#ifndef BOARD_H
#define BOARD_H
#include <REG51.H>
/* Main PCB 60dc58c70ca13cde (see evidence/main_pcb.csv, main_traces.csv).
 * STC89C52RC 40I-PDIP40, 12T. Front view, DC jack at top right.
 * left -> right   SK1   H1     port   resistor to VCC
 * LED3             8    13     P1.7   R5
 * LED2             7    14     P1.6   R4
 * LED1             6    15     P1.5   R3
 * LED0             5    16     P1.4   R2
 * LED pad 1 goes to its resistor, pad 2 to MCU. CAD labels 1=K,2=A!
 * Low-active only if physical anodes face resistors. Confirm on hardware.
 * 5V P1 sink spec 6mA. Use independent 1k series adapters if fitted
 * resistors are 220 ohms. Multiplexing does NOT limit peak current.
 * H5 1=VCC 2=U2.19 3=GND. Isolate 1-2 before powering main PCB.
 * P0 blank, P1.0 LCD E low, P1.1..3 fixed, P2/P3 never driven by test.
 */
#define LED_PORT P1
#define SEGMENTS P0
#define ALL_OFF  0xFEu
#define LEFT_1   0x80u
#define LEFT_2   0x40u
#define LEFT_3   0x20u
#define LEFT_4   0x10u
#define XTAL_HZ 11059200UL
#define T0_RELOAD 0u
#define FRAMES_PER_TENTH 90u
#if XTAL_HZ != 12UL * (256UL-T0_RELOAD) * 4UL * 10UL * FRAMES_PER_TENTH
#error Check clock and timer rate
#endif
#endif
