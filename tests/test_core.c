/* 核心逻辑的电脑端测试。用法：
 *   test_core lunar <逐日表>     对照农历
 *   test_core dump               输出 384 种卦和动画帧，给 compare.js 与点阵模拟.html 对照
 *   test_core unit               其余检查 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../core/lunar.h"
#include "../core/meihua.h"
#include "../core/rng.h"
#include "../core/shake.h"
#include "../core/ndef.h"
#include "../core/anim.h"
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("失败 %d 行: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

static int t_lunar(const char *p)
{
    FILE *f = fopen(p, "r"); int y, m, d, ly, lm, ld, lp, n = 0; lunar_t o;
    if (!f) return puts("打不开对照表"), 1;
    while (fscanf(f, "%d-%d-%d %d %d %d %d", &y, &m, &d, &ly, &lm, &ld, &lp) == 7) {
        int h = n % 23;                                     /* 0–22 点 */
        if (y > 2060) break;                                /* 固件表只到公历 2060 年底 */
        CHECK(lunar_from_solar(y, m, d, h, &o) && o.year == ly && o.month == lm && o.day == ld && o.leap == lp &&
              o.branch == ((ly - 4) % 12) + 1 && o.hour == ((h + 1) / 2) % 12 + 1, "%d-%d-%d", y, m, d);
        n++;
    }
    fclose(f);
    printf("农历逐日对照 %d 天\n", n);
    CHECK(n > 13000, "天数不足");
    /* 23 点换日：与第二天 0 点相同（含跨年、跨月、闰年 2 月） */
    {
        static const int t[][6] = {{2027,2,5,2027,2,6},{2026,12,31,2027,1,1},{2028,2,28,2028,2,29},{2028,2,29,2028,3,1},{2027,4,30,2027,5,1},{2060,12,30,2060,12,31}};
        for (unsigned i = 0; i < sizeof t / sizeof *t; i++) {
            lunar_t a, b;
            CHECK(lunar_from_solar(t[i][0], t[i][1], t[i][2], 23, &a) && lunar_from_solar(t[i][3], t[i][4], t[i][5], 0, &b) && !memcmp(&a, &b, sizeof a), "23 点 %d-%d-%d", t[i][0], t[i][1], t[i][2]);
        }
    }
    CHECK(!lunar_from_solar(2024, 5, 1, 1, &o) && !lunar_from_solar(2061, 1, 1, 1, &o) && !lunar_from_solar(2027, 2, 29, 1, &o) &&
          !lunar_from_solar(2027, 13, 1, 1, &o) && !lunar_from_solar(2027, 1, 0, 1, &o) && !lunar_from_solar(2027, 1, 1, 24, &o), "非法日期应拒绝");
    return 0;
}

static void dump(void)
{
    static const uint16_t T[] = {1, 100, 299, 500, 1000, 2100, 2399, 2400, 2550, 2757, 3000, 3700, 4599, 4600, 4700, 5000, 5049, 5050, 6000, 6600, 6800, 7049, 7100, 8799, 8800, 9000, 9199, 9200, 11800, 12000, 12400, 12499};
    int i, j, k, x, y; cast_t c; fb_t fb;
    for (i = 0; i < 384; i++) {
        lunar_t t = {2027, 8, 1 + i % 12, 0, 1 + i % 30, 1 + (i / 7) % 12};
        int day = t.branch + t.month + t.day, hr = day + t.hour;       /* 反推随机数，使 384 种各出现一次 */
        uint8_t r[3] = {(i / 48 + 800 - day) % 8 + 8 * (i % 5), (i / 6 % 8 + 800 - hr) % 8 + 8 * (i % 11), (i % 6 + 600 - hr) % 6 + 6 * (i % 13)};
        meihua_cast(&t, r, &c);
        printf("C %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n", t.branch, t.month, t.day, t.hour, r[0], r[1], r[2], c.up, c.lo, c.moving, c.ben, c.hu, c.bian, c.grade);
        if (i % 9 == 0 || c.grade == 0)
            for (j = 0; j < (int)(sizeof T / sizeof *T); j++) {
                printf("F %d", T[j]);
                anim_cast(&c, T[j], fb);
                for (y = 0; y < 16; y++) for (x = 0; x < 8; x++) printf(" %d", fb[y][x]);
                puts("");
            }
    }
    (void)k;
}

static double gauss(void) { double s = 0; for (int i = 0; i < 12; i++) s += rand() / (double)RAND_MAX; return s - 6; }
/* 模拟一段动作，返回 起卦次数；*when = 第一次识别到的时间 */
static int sim(int kind, double hz, double g, unsigned seed, int *when)
{
    static const shake_cfg_t cfg = {700, 4, 450, 450, 900, 6000};
    shake_t s; int casts = 0, i; *when = -1; srand(seed); shake_reset(&s);
    for (i = 0; i < 600; i++) {
        double t = i / 100.0, ax = 0, ay = 0, az = 1, ph = 6.28318 * hz * t; int16_t a[3];
        if (kind == 1 && t > .5 && t < 2.5) { ax = g * sin(ph); ay = .3 * g * sin(ph + .7); }       /* 摇 */
        if (kind == 2) { double w = t < 1 ? 0 : t < 1.6 ? (t - 1) / .6 * 1.05 : 1.05; ay = sin(w); az = cos(w); ax = .15 * sin(6.28 * 2 * t); } /* 拿起、转到面前 */
        if (kind == 3) { ax = .25 * sin(6.28 * 1.9 * t); az = 1 + .35 * sin(6.28 * 1.9 * t); }      /* 揣着走路 */
        if (kind == 4 && t > 2 && t < 2.03) az += 4;                                                 /* 放到桌上的一下磕碰 */
        a[0] = (ax + .01 * gauss()) * 1000; a[1] = (ay + .01 * gauss()) * 1000; a[2] = (az + .01 * gauss()) * 1000;
        switch (shake_feed(&s, &cfg, a, i * 10)) { case SHAKE_START: if (*when < 0) *when = i * 10; break; case SHAKE_DONE: casts++; }
    }
    return casts;
}

static void unit(void)
{
    int i, j, w, n; cast_t c; uint8_t b[NDEF_MAX]; char q[64];
    /* 参赛文案里的例子 */
    { lunar_t t; uint8_t r[3] = {3, 13, 5};
      CHECK(lunar_from_solar(2027, 2, 6, 8, &t) && t.branch == 8 && t.month == 1 && t.day == 1 && t.hour == 5, "丁未年正月初一辰时");
      meihua_cast(&t, r, &c);
      CHECK(c.up == 5 && c.lo == 4 && c.moving == 2 && c.hu == 0x20 && c.bian == 0x33, "风雷益 二爻动：%d %d %d %x %x", c.up, c.lo, c.moving, c.hu, c.bian);
      cast_query(&c, q, sizeof q); CHECK(!strcmp(q, "k=542&t=8.1.1.5&r=3.13.5"), "%s", q);
      n = ndef_build("https://a.cn/m", &c, b);
      CHECK(n % 16 == 0 && b[0] == 3 && b[2] == 0xD1 && b[5] == 'U' && b[6] == 4 && b[2 + b[1]] == 0xFE && !memcmp(b + 7, "a.cn/m#k=542&t=8.1.1.5&r=3.13.5", b[4] - 1), "网址记录"); }
    { char p[URL_MAX + 20]; memset(p, 'a', sizeof p); memcpy(p, "https://", 8);
      c.t.branch = 12; c.t.month = 12; c.t.day = 30; c.t.hour = 12; c.r[0] = c.r[1] = c.r[2] = 239;
      p[8 + URL_MAX] = 0; n = ndef_build(p, &c, b); CHECK(n && n <= NDEF_MAX && b[4] == 1 + URL_MAX + 1 + cast_query(&c, q, sizeof q) && !memcmp(b + 7 + URL_MAX + 1, q, strlen(q)) && b[2 + b[1]] == 0xFE, "最长前缀 n=%d len=%d", n, b[4]);
      p[8 + URL_MAX] = 'a'; p[9 + URL_MAX] = 0; CHECK(!ndef_build(p, &c, b), "超长应拒绝"); }
    meihua_cast(NULL, (uint8_t[3]){0, 0, 0}, &c); CHECK(c.up == 8 && c.lo == 8 && c.moving == 6 && !c.has_time, "无时间");
    n = ndef_build("", &c, b); CHECK(n && b[5] == 'T' && b[6] == 2, "文字记录");
    /* 随机数：均匀性（卡方，自由度 383，99.9% 上界约 475）和三个数的独立性 */
    { static int h[384], u[240]; double x2 = 0; for (i = 0; i < 384000; i++) { uint8_t r[3]; rng_mix(i * 7); rng_draw(r); meihua_cast(NULL, r, &c); h[(c.up - 1) * 48 + (c.lo - 1) * 6 + c.moving - 1]++; u[r[0]]++; }
      for (i = 0; i < 384; i++) x2 += (h[i] - 1000.) * (h[i] - 1000.) / 1000;
      printf("384 种结果卡方 %.0f\n", x2); CHECK(x2 < 475 && x2 > 300, "不均匀 %.0f", x2); for (i = 0; i < 240; i++) CHECK(u[i] > 1300, "缺值 %d", i); }
    /* 摇动 */
    { int miss = 0, multi = 0, fals = 0, tot = 0, slow = 0; double hz, g;
      for (hz = 2.5; hz <= 6; hz += .5) for (g = 1.2; g <= 3.6; g += .4) for (j = 0; j < 10; j++) { n = sim(1, hz, g, j, &w); tot++; miss += n == 0; multi += n > 1; slow += w > 1700; }
      for (j = 0; j < 40; j++) for (i = 2; i <= 4; i++) fals += sim(i, 0, 0, j, &w) > 0 || w >= 0;
      printf("摇动 %d 次：漏识别 %d，重复起卦 %d，起步超过 1.2 s %d；拿起/走路/磕碰 120 次误触发 %d\n", tot, miss, multi, slow, fals);
      CHECK(!miss && !multi && !fals && !slow, "摇动识别"); }
    /* 画面不越界、不全黑 */
    { fb_t f; int lit; for (i = 0; i <= 100; i += 5) { anim_battery(300, i, 1, f); lit = 0; for (j = 0; j < 128; j++) lit += f[j / 8][j % 8] > 0; CHECK(lit >= 34, "电量图 %d", i); }
      anim_wait(1200, f); CHECK(f[3][0] > 60, "等待图");
      /* 倒着看 anim_flip 必须正好是“上上”；彩蛋每一帧都有内容、首尾不突兀 */
      { fb_t g; cast_t s; int x, y, same = 1; memset(&s, 0, sizeof s); s.grade = GRADE_SHANGSHANG; anim_cast(&s, ANIM_GRADE + 1000, g); anim_flip(ANIM_FLIP_MS - 600, f);
        for (y = 0; y < 16; y++) for (x = 0; x < 8; x++) same &= f[15 - y][7 - x] == g[y][x]; CHECK(same, "倒过来不是上上");
        for (i = 0; i < 8000; i += 20) { int n1 = 0, n2 = 0, n3 = 0; anim_wait(i, f); for (j = 0; j < 128; j++) n1 += f[j / 8][j % 8] > 0; anim_face(i % ANIM_FACE_MS, f); for (j = 0; j < 128; j++) n2 += f[j / 8][j % 8] > 0; anim_newyear(8, i % 2300 + 40, f); for (j = 0; j < 128; j++) n3 += f[j / 8][j % 8] > 0;
          CHECK(n1 >= 20 && n1 < 50 && n2 == 8 && n3 > 0, "彩蛋画面 %d: %d %d %d", i, n1, n2, n3); } } anim_noise(500, 1, f); lit = 0; for (j = 0; j < 128; j++) lit += f[j / 8][j % 8] > 0; CHECK(lit > 12 && lit < 64, "噪点 %d", lit); }
}

int main(int c, char **v)
{
    if (c > 2 && !strcmp(v[1], "lunar")) t_lunar(v[2]);
    else if (c > 1 && !strcmp(v[1], "dump")) { dump(); return 0; }
    else unit();
    printf(fails ? "共 %d 处失败\n" : "全部通过\n", fails);
    return fails != 0;
}
