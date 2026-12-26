/* 真随机：把 ADC 的热噪声混进随机数池 */
#ifndef NOISE_H
#define NOISE_H
#include <stdint.h>
typedef struct { uint16_t n, min, max, top; } noise_t;   /* 样本数、最小、最大、最常见的值出现的次数 */
void noise_mix(void);                   /* 约 10 ms；每次随机起卦前调用 */
void noise_stat(noise_t *t, int bat);   /* 自检用：bat = 0 温度传感器，1 电池分压脚 */
int  noise_ok(void);                    /* 上一次采样里读数有没有在跳动；0 = ADC 可能卡住 */
#endif
