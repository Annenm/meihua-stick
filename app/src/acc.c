#include "board.h"
#include "i2c.h"
#include "acc.h"

int acc_present(void)
{
    uint8_t id = 0;
    return i2c_read(ADDR_ACC, 0x0F, &id, 1, 0) && id == 0x44;
}

void acc_sample_mode(void)
{
    uint8_t d[6];
    static const uint8_t r[] = {0x54, 0x0C, 0x00, 0x01};    /* CTRL1–4：100 Hz 高性能；BDU + 地址自增；INT1 = DRDY */
    i2c_reg(ADDR_ACC, 0x3F, 0x00);
    i2c_reg(ADDR_ACC, 0x25, 0x14);                          /* ±4 g，低噪声 */
    i2c_write(ADDR_ACC, 0x20, r, 4);
    i2c_read(ADDR_ACC, 0x28, d, 6, 0);
}

void acc_wake_mode(uint8_t ths)
{
    uint8_t src;
    static const uint8_t r[] = {0x20, 0x0C, 0x10, 0x20};    /* 12.5 Hz 低功耗；锁存；INT1 = 唤醒事件 */
    i2c_reg(ADDR_ACC, 0x25, 0x00);                          /* ±2 g */
    i2c_reg(ADDR_ACC, 0x34, ths & 0x3F);
    i2c_reg(ADDR_ACC, 0x35, 0x00);
    i2c_write(ADDR_ACC, 0x20, r, 4);
    i2c_reg(ADDR_ACC, 0x3F, 0x20);
    delay_ms(250);                                          /* 等滤波器稳定，再清掉切换时的误报 */
    i2c_read(ADDR_ACC, 0x38, &src, 1, 0);
}

void acc_power_down(void)
{
    i2c_reg(ADDR_ACC, 0x3F, 0x00);
    i2c_reg(ADDR_ACC, 0x23, 0x00);
    i2c_reg(ADDR_ACC, 0x20, 0x00);
}

int acc_read(int16_t mg[3], uint32_t *raw)
{
    uint8_t d[6];
    int i;
    if (!i2c_read(ADDR_ACC, 0x28, d, 6, 0)) return 0;
    for (i = 0; i < 3; i++) mg[i] = (int32_t)(int16_t)(d[2 * i] | d[2 * i + 1] << 8) * 125 / 1024;
    *raw = (uint32_t)d[0] << 24 ^ (uint32_t)d[2] << 16 ^ (uint32_t)d[4] << 8 ^ d[1] ^ (uint32_t)d[3] << 12 ^ (uint32_t)d[5] << 20;
    return 1;
}
