#include "shake.h"
#include <string.h>

void shake_reset(shake_t *s) { memset(s, 0, sizeof(*s)); }

int shake_feed(shake_t *s, const shake_cfg_t *c, const int16_t a[3], uint32_t now)
{
    int32_t d[3], m2 = 0, dot = 0;
    int i, over;

    if (!s->primed) {
        for (i = 0; i < 3; i++) s->lp[i] = (int32_t)a[i] * 64;
        s->primed = 1;
    }
    for (i = 0; i < 3; i++) {
        d[i] = a[i] - s->lp[i] / 64;
        s->lp[i] += d[i] * 2;                   /* 时间常数约 0.3 s */
        m2 += d[i] * d[i];
        dot += d[i] * s->last[i] / 16;
    }
    over = m2 > (int32_t)c->ths_mg * c->ths_mg;
    if (over) {
        s->last_over = now;
        /* 方向反过来才算新的一下：平移、转动或放下时的单次冲击不会连续计数 */
        if (s->n == 0 || (dot < 0 && now - s->peak_t >= 40)) {
            if (s->n && now - s->peak_t > c->window_ms) s->n = 0;
            if (s->n < 255) s->n++;
            s->peak_t = now;
            for (i = 0; i < 3; i++) s->last[i] = d[i];
        }
    }
    if (!s->active) {
        if (s->n && now - s->peak_t > c->window_ms) s->n = 0;
        if (s->n >= c->peaks) { s->active = 1; s->start = now; return SHAKE_START; }
        return SHAKE_NONE;
    }
    if ((now - s->last_over >= c->end_ms && now - s->start >= c->min_ms) || now - s->start >= c->max_ms) {
        shake_reset(s);
        return SHAKE_DONE;
    }
    return SHAKE_GOING;
}
