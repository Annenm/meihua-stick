/* 软件 I2C（PA12/PA14 不是硬件 I2C 引脚），约 300–400 kHz */
#ifndef I2C_H
#define I2C_H
#include <stdint.h>
#define ADDR_LED  0x34
#define ADDR_ACC  0x19
#define ADDR_NFC  0x55
void i2c_on(void);                                              /* 打开上拉和 NFC 标签电源 */
int  i2c_write(uint8_t addr, uint8_t reg, const uint8_t *d, int n);     /* 成功返回 1 */
int  i2c_read(uint8_t addr, uint8_t reg, uint8_t *d, int n, int gap);   /* gap：NTAG 要先停止、隔 50 µs 再读 */
int  i2c_reg(uint8_t addr, uint8_t reg, uint8_t v);
#endif
