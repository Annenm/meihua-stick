/* 公历 → 农历（查表，北京时间）。约定：正月初一换年；23 点起算第二天；闰月按原月数 */
#ifndef LUNAR_H
#define LUNAR_H
#include <stdint.h>
typedef struct {
    uint16_t year;      /* 农历年（正月初一所在的公历年） */
    uint8_t  branch;    /* 年支 子=1 … 亥=12 */
    uint8_t  month;     /* 1–12，闰月同本月 */
    uint8_t  leap;
    uint8_t  day;       /* 1–30 */
    uint8_t  hour;      /* 时支 子=1 … 亥=12 */
} lunar_t;
/* 成功返回 1；日期非法或超出表范围返回 0 */
int lunar_from_solar(uint16_t y, uint8_t m, uint8_t d, uint8_t hour24, lunar_t *out);
#endif
