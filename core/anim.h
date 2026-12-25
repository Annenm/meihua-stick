/* 8×16 点阵画面。fb[行][列]，行 0 在最上，0–255 为视觉亮度（伽马在驱动里做） */
#ifndef ANIM_H
#define ANIM_H
#include "meihua.h"
typedef uint8_t fb_t[16][8];
/* 时间线与 点阵模拟.html 一致；摇动画面单独用 anim_noise */
#define ANIM_FORM   0                   /* 成卦 */
#define ANIM_BEN    2400                /* 本卦 */
#define ANIM_HU     4600                /* 互卦 */
#define ANIM_BIAN   6600                /* 变卦 */
#define ANIM_GRADE  8800                /* 签等 */
#define ANIM_FADE   11800
#define ANIM_END    12500
void anim_cast(const cast_t *c, uint32_t t, fb_t fb);
void anim_noise(uint32_t t, uint32_t seed, fb_t fb);
void anim_wait(uint32_t t, fb_t fb);            /* 拿起后等待摇动：微亮梅花呼吸 */
#define ANIM_NOTIME_MS 2400
void anim_notime(uint32_t t, fb_t fb);          /* 未校时：钟面闪烁 */
void anim_battery(uint32_t t, uint8_t pct, uint8_t charging, fb_t fb);
#define ANIM_LOWBAT_MS 1500
void anim_lowbat(uint32_t t, fb_t fb);
void anim_upgrade(fb_t fb);                     /* 进入升级：向上箭头 */
#endif
