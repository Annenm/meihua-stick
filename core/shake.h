/* 摇动识别。每 10 ms 送入一次三轴加速度（mg） */
#ifndef SHAKE_H
#define SHAKE_H
#include <stdint.h>
typedef struct { int16_t ths_mg; uint8_t peaks; uint16_t window_ms, end_ms, min_ms, max_ms; } shake_cfg_t;
typedef struct {
    int32_t lp[3];              /* 重力低通，mg × 64 */
    int32_t last[3];            /* 上一次峰值方向 */
    uint32_t start, last_over;
    uint32_t peak_t;
    uint8_t n, primed, active;
} shake_t;
enum { SHAKE_NONE, SHAKE_START, SHAKE_GOING, SHAKE_DONE };
void shake_reset(shake_t *s);
int shake_feed(shake_t *s, const shake_cfg_t *c, const int16_t a[3], uint32_t now_ms);
#endif
