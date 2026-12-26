/* LIS2DW12 */
#ifndef ACC_H
#define ACC_H
#include <stdint.h>
int  acc_present(void);
void acc_sample_mode(void);                     /* 100 Hz ±4 g，INT1 = 数据就绪 */
void acc_wake_mode(uint8_t ths);                /* 12.5 Hz 低功耗，INT1 = 有动作（锁存） */
void acc_wake_clear(void);                      /* 切换后等 250 ms 再调用，清掉误报 */
void acc_power_down(void);
int  acc_read(int16_t mg[3], uint32_t *raw);    /* raw：给随机数用的原始数据 */
#endif
