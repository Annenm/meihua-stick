#include "anim.h"
#include <string.h>

/* 位图：bit7 = 最左列 */
static const uint8_t G_SHANGSHANG[16] = {0x18,0x18,0x1F,0x1F,0x18,0xFF,0xFF,0,0,0x18,0x18,0x1F,0x1F,0x18,0xFF,0xFF};
static const uint8_t G_ZHONGSHANG[16] = {0x18,0xFF,0xDB,0xDB,0xFF,0x18,0x18,0,0,0x18,0x18,0x1F,0x1F,0x18,0xFF,0xFF};
static const uint8_t G_SHANG[16]      = {0,0,0x18,0x18,0x18,0x1F,0x1F,0x18,0x18,0x18,0x18,0x18,0xFF,0xFF,0,0};
static const uint8_t G_ZHONG[16]      = {0,0,0x18,0x18,0xFF,0xFF,0xDB,0xDB,0xDB,0xFF,0xFF,0x18,0x18,0x18,0,0};
static const uint8_t G_XIA[16]        = {0,0,0xFF,0xFF,0x18,0x18,0x1E,0x1E,0x18,0x18,0x18,0x18,0x18,0x18,0,0};
static const uint8_t G_XIAXIA[16]     = {0xFF,0xFF,0x18,0x1E,0x1E,0x18,0x18,0,0,0xFF,0xFF,0x18,0x1E,0x1E,0x18,0x18};
static const uint8_t *const G_GRADE[6] = {G_XIAXIA, G_XIA, G_ZHONG, G_ZHONGSHANG, G_SHANG, G_SHANGSHANG};
static const uint8_t G_PLUM[16]  = {0,0,0,0,0x18,0x18,0xDB,0xE7,0x24,0x66,0x42,0,0,0,0,0};
static const uint8_t G_CLOCK[16] = {0,0,0,0,0x3C,0x42,0x91,0x91,0x9D,0x81,0x42,0x3C,0,0,0,0};
static const uint8_t G_BATT[16]  = {0x3C,0xFF,0x81,0x81,0x81,0x81,0x81,0x81,0x81,0x81,0x81,0x81,0x81,0x81,0x81,0xFF};
static const uint8_t G_ARROW[16] = {0,0,0x18,0x3C,0x7E,0xFF,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0,0,0};

/* cos 的四分之一周期，×255 */
static const uint8_t COSQ[17] = {255,254,250,244,236,225,212,197,180,162,142,120,98,74,50,25,0};

/* 相位 0–1023 为一周，返回 0–255 = (1 + cos) / 2 */
static uint8_t wave(uint32_t ph)
{
    uint32_t q, f;
    int32_t v;
    ph &= 1023;
    q = ph & 255;
    if (ph & 256) q = 256 - q;
    f = q & 15;
    v = q == 256 ? 0 : (COSQ[q >> 4] * (16 - (int32_t)f) + COSQ[(q >> 4) + 1] * (int32_t)f + 8) / 16;
    if (ph >= 256 && ph < 768) v = -v;
    return (uint8_t)((255 + v + 1) / 2);
}

static uint8_t ramp(uint32_t u, uint32_t len) { return u >= len ? 255 : u * 255 / len; }

static void bitmap(const uint8_t g[16], uint8_t k, fb_t fb)
{
    int x, y;
    for (y = 0; y < 16; y++)
        for (x = 0; x < 8; x++)
            if ((g[y] >> (7 - x)) & 1) fb[y][x] = k;
}

/* 第 i 爻（0 = 初爻）；open 0–255 = 从中间向两边展开的程度 */
static void yao(int i, int yang, uint8_t k, uint8_t open, fb_t fb)
{
    int x, y = i < 3 ? 12 - 2 * i : 11 - 2 * i;
    for (x = 0; x < 8; x++) {
        int c2 = x < 4 ? 7 - 2 * x : 2 * x - 7;         /* 到中线距离 ×2：1,3,5,7 */
        if ((yang || c2 > 2) && c2 * 255 <= 8 * open + 5 && fb[y][x] < k)
            fb[y][x] = k;
    }
}

static void hexagram(uint8_t lines, uint8_t k, fb_t fb)
{
    int i;
    for (i = 0; i < 6; i++) yao(i, (lines >> i) & 1, k, 255, fb);
}

static void mark(int n, fb_t fb)                        /* 底行三段对应丝印 本 互 变 */
{
    fb[15][3 * n] = fb[15][3 * n + 1] = 140;
}

static void cross(uint8_t a, uint8_t b, uint32_t u, int m, fb_t fb)
{
    uint8_t k = ramp(u, 450);
    if (k < 255) hexagram(a, 255 - k, fb);
    hexagram(b, k, fb);
    mark(m, fb);
}

void anim_cast(const cast_t *c, uint32_t t, fb_t fb)
{
    int i;
    memset(fb, 0, sizeof(fb_t));
    if (t < ANIM_BEN) {
        for (i = 0; i < 6; i++)
            if (t > (uint32_t)i * 380) yao(i, (c->ben >> i) & 1, 255, ramp(t - i * 380, 300), fb);
        mark(0, fb);
    } else if (t < ANIM_HU) {
        uint32_t u = t - ANIM_BEN;
        uint8_t w = wave(u * 1434 / 1000);              /* 1.4 Hz */
        for (i = 0; i < 6; i++)
            yao(i, (c->ben >> i) & 1, i == c->moving - 1 ? 64 + w * 191 / 255 : 255, 255, fb);
        mark(0, fb);
    } else if (t < ANIM_BIAN) {
        cross(c->ben, c->hu, t - ANIM_HU, 1, fb);
    } else if (t < ANIM_GRADE) {
        cross(c->hu, c->bian, t - ANIM_BIAN, 2, fb);
    } else if (t < ANIM_END) {
        uint8_t k = t > ANIM_FADE ? 255 - ramp(t - ANIM_FADE, ANIM_END - ANIM_FADE) : ramp(t - ANIM_GRADE, 400);
        bitmap(G_GRADE[c->grade], k, fb);
    }
}

void anim_noise(uint32_t t, uint32_t seed, fb_t fb)
{
    int x, y;
    uint32_t s = (seed ^ (t / 70 + 1) * 0x9E3779B9u) | 1;
    memset(fb, 0, sizeof(fb_t));
    for (y = 0; y < 16; y++)
        for (x = 0; x < 8; x++) {
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            if ((s & 1023) < 164u + 12u * y)            /* 越靠下越密，像签筒里的签 */
                fb[y][x] = 77 + ((s >> 10) & 255) * 178 / 255;
        }
}

void anim_wait(uint32_t t, fb_t fb)
{
    memset(fb, 0, sizeof(fb_t));
    bitmap(G_PLUM, 24 + (255 - wave(t * 1024 / 2400)) * 72 / 255, fb);
}

void anim_notime(uint32_t t, fb_t fb)
{
    memset(fb, 0, sizeof(fb_t));
    if (t < ANIM_NOTIME_MS && t % 800 < 520) bitmap(G_CLOCK, 170, fb);
}

void anim_battery(uint32_t t, uint8_t pct, uint8_t charging, fb_t fb)
{
    int y, x, full;
    memset(fb, 0, sizeof(fb_t));
    bitmap(G_BATT, 60, fb);
    full = (pct > 100 ? 100 : pct) * 12 / 100;          /* 内部 12 格，行 14 → 3；行 2 留空 */
    for (y = 0; y < 12; y++) {
        uint8_t k = y < full ? 130 : (charging && y == full ? wave(t * 1024 / 1600) / 2 : 0);
        for (x = 2; x < 6; x++) fb[14 - y][x] = k;
    }
}

void anim_lowbat(uint32_t t, fb_t fb)
{
    int x;
    memset(fb, 0, sizeof(fb_t));
    if (t >= ANIM_LOWBAT_MS) return;
    bitmap(G_BATT, 90, fb);
    if (t % 500 < 300) for (x = 2; x < 6; x++) fb[14][x] = 170;
}

void anim_upgrade(fb_t fb)
{
    memset(fb, 0, sizeof(fb_t));
    bitmap(G_ARROW, 150, fb);
}
