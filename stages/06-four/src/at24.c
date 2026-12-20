#include "locker.h"
#include <intrins.h>

/* Quasi-bidirectional P3 on STC89C52RC. A one releases the line.
 * Single master. No unbounded waits, and a stuck line fails closed. */
#define PAUSE() do { _nop_(); _nop_(); _nop_(); _nop_(); _nop_(); } while (0)
static u8 start_bus(void)
{
    I2C_SDA=1;
    PAUSE();
    I2C_SCL=1;
    PAUSE();
    if (!I2C_SCL || !I2C_SDA) return 0;
    I2C_SDA=0;
    PAUSE();
    I2C_SCL=0;
    return 1;
}
static void stop_bus(void)
{
    I2C_SCL=0;
    I2C_SDA=0;
    PAUSE();
    I2C_SCL=1;
    PAUSE();
    I2C_SDA=1;
    PAUSE();
}
static u8 send(u8 v)
{
    u8 i,ack;
    for (i=0; i<8; ++i) {
        I2C_SDA=(v&0x80u)!=0;
        v<<=1;
        PAUSE();
        I2C_SCL=1;
        PAUSE();
        if (!I2C_SCL) return 0;
        I2C_SCL=0;
    }
    I2C_SDA=1;
    PAUSE();
    I2C_SCL=1;
    PAUSE();
    ack=I2C_SCL && !I2C_SDA;
    I2C_SCL=0;
    return ack;
}
static u8 receive(u8 idx)
{
    u8 i,v;
    v=0;
    I2C_SDA=1;
    for (i=0; i<8; ++i) {
        PAUSE();
        I2C_SCL=1;
        PAUSE();
        if (!I2C_SCL) return 0;
        v<<=1;
        if (I2C_SDA) v|=1;
        I2C_SCL=0;
    }
    I2C_SDA=(idx==7);
    PAUSE();
    I2C_SCL=1;
    PAUSE();
    I2C_SCL=0;
    I2C_SDA=1;
    page[idx]=v;
    return 1;
}
/* Guard both ends of the assigned region even if the caller is faulty. */
static u8 valid_address(u8 addr)
{
    return addr>=EE_BASE && addr<EE_BASE+4*EE_PAGE_SIZE &&
           (addr & (EE_PAGE_SIZE-1u))==0;
}
u8 ee_read(u8 addr)
{
    u8 i,ok;
    if (!valid_address(addr)) return 0;
    ok=start_bus() && send(EE_WRITE_ADDR) && send(addr) &&
       start_bus() && send(EE_READ_ADDR);
    for (i=0; ok && i<8; ++i) ok=receive(i);
    stop_bus();
    return ok;
}
u8 ee_write_start(u8 addr)
{
    u8 i,ok;
    if (!valid_address(addr)) return 0;
    ok=start_bus() && send(EE_WRITE_ADDR) && send(addr);
    for (i=0; ok && i<8; ++i) ok=send(page[i]);
    stop_bus();
    return ok;
}
u8 ee_ready(void)
{
    u8 ack;
    ack=start_bus() && send(EE_WRITE_ADDR);
    stop_bus();
    return ack;
}
