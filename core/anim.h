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
void anim_wait(uint32_t t, fb_t fb);            /* 拿起后等待摇动：梅花，花瓣一片片落下 */
/* 彩蛋：只加画面，不改卦象和签等 */
#define ANIM_FACE_MS    1800
void anim_face(uint32_t t, fb_t fb);            /* 再三渎，渎则不告：闭眼摇头 */
#define ANIM_NEWYEAR_MS 4400
void anim_newyear(uint8_t branch, uint32_t t, fb_t fb);     /* 正月初一第一签：烟花，羊年再出“羊”字 */
#define ANIM_FLIP_MS    4500
void anim_flip(uint32_t t, fb_t fb);            /* 否极泰来：“下下”倒过来是“上上” */
#define ANIM_NOTIME_MS 2400
void anim_notime(uint32_t t, fb_t fb);          /* 未校时：钟面闪烁 */
void anim_battery(uint32_t t, uint8_t pct, uint8_t charging, fb_t fb);
#define ANIM_LOWBAT_MS 1500
void anim_lowbat(uint32_t t, fb_t fb);
void anim_upgrade(fb_t fb);                     /* 进入升级：向上箭头 */
#endif
