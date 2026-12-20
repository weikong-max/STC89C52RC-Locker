#include "cabinet.h"
#include <intrins.h>

/* Classic 12T quasi-bidirectional GPIO. 1 releases a line.
 * No loops waiting on pins. AT24C02 is the sole slave, no stretching.
 * 5 NOPs = 5.43 us at 11.0592 MHz. Interrupts may extend the period. */
#define GAP() do { _nop_(); _nop_(); _nop_(); _nop_(); _nop_(); } while (0)

static u8 start_bus(void)
{
    EE_SDA = 1;
    GAP();
    EE_SCL = 1;
    GAP();
    if (!EE_SCL || !EE_SDA) return 0;
    EE_SDA = 0;
    GAP();
    EE_SCL = 0;
    return 1;
}

static void stop_bus(void)
{
    EE_SCL = 0;
    EE_SDA = 0;
    GAP();
    EE_SCL = 1;
    GAP();
    EE_SDA = 1;
    GAP();
}

static u8 send_byte(u8 v)
{
    u8 n, ack;
    for (n = 0; n < 8; ++n) {
        EE_SDA = (v & 0x80) != 0;
        GAP();
        EE_SCL = 1;
        GAP();
        EE_SCL = 0;
        v <<= 1;
    }
    EE_SDA = 1;
    GAP();
    EE_SCL = 1;
    GAP();
    ack = EE_SCL && !EE_SDA;
    EE_SCL = 0;
    return ack;
}

static u8 receive_byte(u8 last)
{
    u8 n, v = 0;
    EE_SDA = 1;
    for (n = 0; n < 8; ++n) {
        GAP();
        EE_SCL = 1;
        GAP();
        v <<= 1;
        if (EE_SDA) v |= 1;
        EE_SCL = 0;
    }
    EE_SDA = last != 0;
    GAP();
    EE_SCL = 1;
    GAP();
    EE_SCL = 0;
    EE_SDA = 1;
    return v;
}

u8 ee_ready(void)
{
    u8 ok;
    ok = start_bus() && send_byte(EEPROM_W);
    stop_bus();
    return ok;
}

u8 ee_read(u8 address)
{
    u8 i, ok;
    ok = start_bus() && send_byte(EEPROM_W) && send_byte(address)
          && start_bus() && send_byte(EEPROM_R);
    if (ok)
        for (i = 0; i < 8; ++i) page_buf[i] = receive_byte(i == 7);
    stop_bus();
    return ok;
}

u8 ee_write(u8 address)
{
    u8 i, ok;
    ok = start_bus() && send_byte(EEPROM_W) && send_byte(address);
    for (i = 0; i < 8 && ok; ++i) ok = send_byte(page_buf[i]);
    stop_bus();
    return ok;
}
