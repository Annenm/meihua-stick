#include "rng.h"
static uint32_t s[4] = {0x243F6A88, 0x85A308D3, 0x13198A2E, 0x03707344};

static uint32_t rotl(uint32_t x, int k) { return (x << k) | (x >> (32 - k)); }

/* xoshiro128** 的状态更新 */
static uint32_t next(void)
{
    uint32_t r = rotl(s[1] * 5, 7) * 9, t = s[1] << 9;
    s[2] ^= s[0]; s[3] ^= s[1]; s[1] ^= s[2]; s[0] ^= s[3];
    s[2] ^= t; s[3] = rotl(s[3], 11);
    return r;
}

void rng_mix(uint32_t v)
{
    v *= 0xCC9E2D51; v = rotl(v, 15); v *= 0x1B873593;
    s[0] ^= v; s[2] += rotl(v, 13);
    if (!(s[0] | s[1] | s[2] | s[3])) s[1] = 1;
    next();
}

void rng_draw(uint8_t r[3])
{
    int i;
    for (i = 0; i < 12; i++) next();
    for (i = 0; i < 3; i++) {
        uint8_t v;
        do v = next() >> 24; while (v >= 240);      /* 240 能被 8 和 6 整除，取模后均匀 */
        r[i] = v;
    }
}
