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
static const uint8_t G_PLUM[16]  = {0,0,0,0,0x18,0x18,0,0xDB,0xDB,0,0x66,0x66,0,0,0,0};   /* 五瓣加花蕊 */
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

static void dot(int x, int y, uint8_t k, fb_t fb)
{
    if (x >= 0 && x < 8 && y >= 0 && y < 16 && fb[y][x] < k) fb[y][x] = k;
}

void anim_wait(uint32_t t, fb_t fb)
{
    static const uint8_t X0[8] = {2, 5, 3, 6, 1, 4, 6, 3};      /* 各花瓣的起点列 */
    static const int8_t SWAY[8] = {0, 1, 1, 0, 0, -1, -1, 0};
    int i, x, y;
    memset(fb, 0, sizeof(fb_t));
    bitmap(G_PLUM, 24 + (255 - wave(t * 1024 / 2400)) * 72 / 255, fb);
    for (y = 0; y < 8; y++) memcpy(fb[y], fb[y + 4], 8);        /* 花移到上半部，下面留给花瓣 */
    for (y = 8; y < 12; y++) memset(fb[y], 0, 8);
    for (i = 0; i < 8; i++) {
        uint32_t s = i * 800 + 300, u;
        if (t < s) break;
        u = t - s;
        if (u >= 2400) { dot((X0[i] + SWAY[7]) & 7, 15, 40, fb); continue; }       /* 落在底行，越积越多 */
        y = 8 * 256 + u * (7 * 256) / 2400;                     /* 行 8 → 15，相邻两行按比例分亮度 */
        x = X0[i] + (y / 256 >= 15 ? 0 : SWAY[(u / 300 + i) & 7]);
        dot(x, y / 256, 120 * (256 - y % 256) / 256, fb);
        dot(x, y / 256 + 1, 120 * (y % 256) / 256, fb);
    }
}

void anim_face(uint32_t t, fb_t fb)
{
    static const int8_t DX[4] = {-1, 0, 1, 0};
    static const uint8_t F[6] = {0x66, 0, 0, 0, 0x18, 0x24};    /* 闭着的双眼，撇着的嘴 */
    int x, y, d = t < 300 || t >= 1500 ? 0 : DX[(t - 300) / 150 % 4];
    memset(fb, 0, sizeof(fb_t));
    for (y = 0; y < 6; y++)
        for (x = 0; x < 8; x++)
            if ((F[y] >> (7 - x)) & 1) dot(x + d, y + 5, 200, fb);
}

/* 一朵烟花：先升空，再炸开成圈。cx、cy 用半格坐标 */
static void burst(uint32_t t, int cx, int cy, fb_t fb)
{
    int x, y;
    if (t < 450) {
        y = 15 - (int)(t * (15 - cy / 2) / 450);
        dot(cx / 2, y, 220, fb); dot(cx / 2, y + 1, 90, fb); dot(cx / 2, y + 2, 35, fb);
        return;
    }
    t -= 450;
    if (t >= 800) return;
    for (y = 0; y < 16; y++)
        for (x = 0; x < 8; x++) {
            int dx = 2 * x - cx, dy = 2 * y - cy, r = 1 + (int)t * 12 / 800, d2 = dx * dx + dy * dy, k = 255 - (int)t * 255 / 800;
            if (d2 >= (r - 1) * (r - 1) && d2 <= (r + 1) * (r + 1)) dot(x, y, k, fb);
            else if (d2 < (r - 1) * (r - 1) && ((x * 5 + y * 3 + t / 90) & 3) == 0) dot(x, y, k / 3, fb);     /* 圈里的余烬 */
        }
}

void anim_newyear(uint8_t branch, uint32_t t, fb_t fb)
{
    static const uint8_t YANG[16] = {0, 0, 0, 0x42, 0x24, 0xFF, 0x18, 0x7E, 0x18, 0xFF, 0x18, 0x18, 0x18, 0, 0, 0};
    memset(fb, 0, sizeof(fb_t));
    if (t < 2800) {
        burst(t, 7, 9, fb);
        if (t >= 850) burst(t - 850, 4, 14, fb);
        if (t >= 1500) burst(t - 1500, 10, 8, fb);
        return;
    }
    t -= 2800;
    bitmap(branch == 8 ? YANG : G_PLUM, t < 300 ? ramp(t, 300) : t < 1300 ? 255 : 255 - ramp(t - 1300, 300), fb);
}

/* 画的是倒过来的“上上”，所以倒着拿正好是正的 */
void anim_flip(uint32_t t, fb_t fb)
{
    int x, y, i;
    uint8_t k = t < 500 ? 90 : t < 900 ? 90 + (t - 500) * 165 / 400 : t > ANIM_FLIP_MS - 600 ? (uint32_t)(255 - ramp(t - (ANIM_FLIP_MS - 600), 600)) : 255;
    memset(fb, 0, sizeof(fb_t));
    for (y = 0; y < 16; y++)
        for (x = 0; x < 8; x++)
            if ((G_SHANGSHANG[15 - y] >> x) & 1) fb[y][x] = k;
    if (t < 1800) {                                             /* 两颗光点沿边框相对绕一圈 */
        for (i = 0; i < 5; i++) {
            int p = (int)(t * 44 / 1800) - i, q;
            if (p < 0) break;
            for (q = 0; q < 2; q++) {
                int n = p % 44;
                x = n < 8 ? n : n < 22 ? 7 : n < 30 ? 29 - n : 0;
                y = n < 8 ? 0 : n < 22 ? n - 7 : n < 30 ? 15 : 44 - n;
                if (q) { x = 7 - x; y = 15 - y; }
                dot(x, y, 255 - i * 50, fb);
            }
        }
    } else if (t < ANIM_FLIP_MS - 600) {                        /* 空白处闪星 */
        for (i = 0; i < 6; i++) {
            uint32_t c = (t + i * 170) / 500, h = (c * 2654435761u + i * 40503u) >> 7;
            uint8_t w = 255 - wave((t + i * 170) % 500 * 1024 / 500);
            x = h & 7; y = (h >> 3) & 15;
            if (!((G_SHANGSHANG[15 - y] >> x) & 1)) dot(x, y, w / 2 + w / 5, fb);
        }
    }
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
