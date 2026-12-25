#include "meihua.h"
#include <string.h>

/* 卦 1–8 → 三爻（bit0 = 下爻） */
static const uint8_t TRI[9] = {0, 7, 3, 5, 1, 6, 2, 4, 0};
/* 三爻 → 卦 */
static const uint8_t NUM[8] = {8, 4, 6, 2, 7, 3, 5, 1};
/* 五行按相生顺序编号：木0 火1 土2 金3 水4；生 = +1，克 = +2 */
static const uint8_t ELE[9] = {0, 3, 3, 1, 0, 0, 4, 2, 2};

static uint8_t mod(uint16_t v, uint8_t n) { v %= n; return v ? v : n; }

void meihua_cast(const lunar_t *t, const uint8_t r[3], cast_t *o)
{
    uint16_t day = 0, hour = 0;
    uint8_t ti, yo, y2;

    memset(o, 0, sizeof(*o));
    if (t) {
        o->t = *t;
        o->has_time = 1;
        day = t->branch + t->month + t->day;
        hour = t->hour;
    }
    if (r)
        memcpy(o->r, r, 3);
    else
        o->timed = 1;

    o->up = mod(day + o->r[0], 8);
    o->lo = mod(day + hour + o->r[1], 8);
    o->moving = mod(day + hour + o->r[2], 6);
    o->ben = TRI[o->lo] | (TRI[o->up] << 3);
    o->hu = ((o->ben >> 1) & 7) | (((o->ben >> 2) & 7) << 3);
    o->bian = o->ben ^ (1 << (o->moving - 1));

    /* 动爻所在的卦为用，另一卦为体 */
    if (o->moving <= 3) {
        ti = ELE[o->up]; yo = ELE[o->lo]; y2 = ELE[NUM[o->bian & 7]];
    } else {
        ti = ELE[o->lo]; yo = ELE[o->up]; y2 = ELE[NUM[o->bian >> 3]];
    }
    switch ((yo + 5 - ti) % 5) {
    case 0:  o->grade = GRADE_SHANG; break;         /* 比和 */
    case 4:  o->grade = GRADE_SHANGSHANG; break;    /* 用生体 */
    case 2:  o->grade = GRADE_ZHONGSHANG; break;    /* 体克用 */
    case 1:  o->grade = GRADE_ZHONG; break;         /* 体生用 */
    default:                                        /* 用克体；变后仍克为下下 */
        o->grade = (ti + 5 - y2) % 5 == 2 ? GRADE_XIAXIA : GRADE_XIA;
        break;
    }
}
