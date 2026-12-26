/* 熵池：ADC 热噪声、摇动的时间抖动和加速度计末位噪声 → 三个独立、均匀的 0–239 */
#ifndef RNG_H
#define RNG_H
#include <stdint.h>
void rng_mix(uint32_t v);
void rng_draw(uint8_t r[3]);
#endif
