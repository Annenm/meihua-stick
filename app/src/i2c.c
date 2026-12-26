#include "board.h"
#include "i2c.h"

/* 开漏：输出寄存器恒为 0，靠方向寄存器拉低或放开 */
#define LOW(p)   (R32_PA_DIR |= (p))
#define REL(p)   (R32_PA_DIR &= ~(p))
#define SDA_IN() (R32_PA_PIN & PIN_SDA)
static uint8_t bad;             /* 本次通信里总线没有按预期放开：后面全部作废，尽快返回 */

__HIGH_CODE static void hold(void) { uint32_t t = ticks(); while (ticks() - t < 60); }   /* 1 us；加上指令开销，SCL 低电平约 1.6 us，规格最少 1.3 us */
__HIGH_CODE static void scl_up(void)
{
    uint32_t t = ticks();
    REL(PIN_SCL);
    while (!(R32_PA_PIN & PIN_SCL))
        if (bad || ticks() - t > 60000) { bad = 1; break; }     /* 允许从机拉长时钟，最多 1 ms；超时一次就不再等 */
    hold();
}
__HIGH_CODE static void start(void) { REL(PIN_SDA); hold(); scl_up(); if (!SDA_IN()) bad = 1; LOW(PIN_SDA); hold(); LOW(PIN_SCL); hold(); }
__HIGH_CODE static void stop(void)  { LOW(PIN_SDA); hold(); scl_up(); REL(PIN_SDA); hold(); }
__HIGH_CODE static int put(uint8_t v)
{
    int i, ack;
    if (bad) return 0;
    for (i = 0; i < 8; i++, v <<= 1) {
        if (v & 0x80) REL(PIN_SDA); else LOW(PIN_SDA);
        hold(); scl_up(); LOW(PIN_SCL);
    }
    REL(PIN_SDA); hold(); scl_up();
    ack = !SDA_IN() && !bad;
    LOW(PIN_SCL); hold();
    return ack;
}
__HIGH_CODE static uint8_t get(int ack)
{
    int i; uint8_t v = 0;
    if (bad) return 0xFF;
    REL(PIN_SDA);
    for (i = 0; i < 8; i++) { hold(); scl_up(); v = v << 1 | !!SDA_IN(); LOW(PIN_SCL); }
    if (ack) LOW(PIN_SDA);
    hold(); scl_up(); LOW(PIN_SCL); REL(PIN_SDA); hold();
    return v;
}

/* 释放卡住的总线 */
static void recover(void)
{
    int i;
    bad = 0;
    for (i = 0; i < 9 && !SDA_IN() && !bad; i++) { LOW(PIN_SCL); hold(); scl_up(); }
    stop();
}

void i2c_on(void)
{
    R32_PA_CLR = PIN_SCL | PIN_SDA;
    R32_PA_OUT |= PIN_I2C_VCC;
    delay_ms(5);
    recover();
}

int i2c_write(uint8_t a, uint8_t reg, const uint8_t *d, int n)
{
    int ok;
    if (bad) recover();
    bad = 0;
    start();
    ok = put(a << 1) && put(reg);
    while (ok && n--) ok = put(*d++);
    stop();
    return ok && !bad;
}

int i2c_read(uint8_t a, uint8_t reg, uint8_t *d, int n, int gap)
{
    int ok;
    if (bad) recover();
    bad = 0;
    start();
    ok = put(a << 1) && put(reg);
    if (gap || !ok) stop();
    if (!ok) return 0;
    if (gap) DelayUs(60);
    start();
    ok = put(a << 1 | 1);
    if (ok) while (n--) *d++ = get(n || gap);       /* NTAG 要求最后一个字节也应答 */
    stop();
    return ok && !bad;
}

int i2c_reg(uint8_t a, uint8_t reg, uint8_t v) { return i2c_write(a, reg, &v, 1); }
