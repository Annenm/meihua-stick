#include "lunar.h"
#include "lunar_table.h"

static uint8_t is_leap(uint16_t y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

int lunar_from_solar(uint16_t y, uint8_t m, uint8_t d, uint8_t h, lunar_t *o)
{
    static const uint8_t ml[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    uint16_t doy = 0, i, n, start;
    uint32_t t;
    uint8_t leap, mon;

    if (y < LUNAR_Y0 || y > LUNAR_Y1 || m < 1 || m > 12 || h > 23 || d < 1 ||
        d > ml[m - 1] + (m == 2 && is_leap(y)))
        return 0;
    for (i = 1; i < m; i++)
        doy += ml[i - 1] + (i == 2 && is_leap(y));
    doy += d - 1;                       /* 1 月 1 日 = 0 */
    if (h == 23)
        doy++;                          /* 12 月 31 日 23 点仍落在同一农历年里，可以直接加 */

    t = lunar_tab[y - LUNAR_Y0];
    start = (t >> 17) & 0x3F;
    if (doy < start) {                  /* 正月初一之前：属于上一农历年 */
        if (y == LUNAR_Y0)
            return 0;
        y--;
        doy += 365 + is_leap(y);
        t = lunar_tab[y - LUNAR_Y0];
        start = (t >> 17) & 0x3F;
    }
    doy -= start;
    leap = (t >> 13) & 0x0F;
    for (i = 0; i < 12u + (leap != 0); i++) {
        n = 29 + ((t >> i) & 1);
        if (doy < n)
            break;
        doy -= n;
    }
    mon = i + 1;                        /* 第几个月（含闰月） */
    o->leap = 0;
    if (leap && mon > leap) {
        o->leap = (mon == leap + 1);
        mon--;
    }
    o->year = y;
    o->month = mon;
    o->day = doy + 1;
    o->branch = (y + 8) % 12 + 1;       /* 2020 年为子年 */
    o->hour = ((h + 1) / 2) % 12 + 1;
    return 1;
}
