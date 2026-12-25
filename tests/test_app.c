/* 在电脑上跑真正的 main.c / led.c / acc.c / nfc.c / store.c，芯片和引脚用替身，时间是虚拟的 */
#include <math.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "board.h"
#include "i2c.h"
#include "usb.h"
#include "store.h"

uint32_t R32_PA_PIN, R32_PB_PIN, R32_PB_OUT, R32_PB_CLR; uint8_t R8_GLOB_RESET_KEEP;
static mock_tick tk; mock_tick *SysTick = &tk;
int app_main(void);

static uint64_t us, end_us, fed; static jmp_buf out; static uint32_t max_gap;
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("  失败 %d 行: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

/* ---- 外界：由脚本决定 ---- */
static struct { uint32_t ms; char what; int v; const char *s; } ev[64]; static int nev, iev;
static int gy = 0, gz = 1000; static int key, vbus_, field, motion, mv = 3900, chg = 1, pc, asleep, iap, sleeps; static uint64_t slept;
static const char *line; static char reply[4096];
/* ---- 芯片 ---- */
static uint8_t acc[64], tag[64][16], ledr[256], flash[1024]; static uint64_t drdy; static int accint, bad_nfc, led_frames, led_peak, ee_wr; static uint64_t tag_busy;
static int casts_lit; static time_t rtc0; static uint64_t rtc_us; static uint64_t lit_us, last_us;

static void world(void)
{
    double t = us / 1e6;
    while (iev < nev && us >= ev[iev].ms * 1000ull) {
        switch (ev[iev].what) { case 'k': key = ev[iev].v; break; case 'v': vbus_ = ev[iev].v; break; case 'f': field = ev[iev].v; break;
        case 'm': motion = ev[iev].v; break; case 'b': mv = ev[iev].v; break; case 'g': gy = ev[iev].v; gz = 600; break; case 'l': line = ev[iev].s; break; case 'p': pc = ev[iev].v; break; }
        iev++;
    }
    if (acc[0x3F] & 0x20) { if (motion) accint = 1; }                   /* 唤醒模式，锁存 */
    else if (acc[0x23] & 1) { if (us - drdy >= 10000) { drdy = us; accint = 1; } }
    else accint = 0;
    if (R32_PB_CLR) { R32_PB_OUT &= ~R32_PB_CLR; R32_PB_CLR = 0; }
    R32_PA_PIN = field ? 0 : PIN_NFC_FD; if (!(vbus_ && chg)) R32_PA_PIN |= PIN_CHRG;
    R32_PB_PIN = (key ? 0 : PIN_KEY) | (vbus_ ? PIN_VBUS_DET : 0) | (accint ? PIN_ACC_INT : 0);
    if (R32_PB_OUT & PIN_LED_SDB) { int i; for (i = 1; i <= 128; i++) if (ledr[i]) { lit_us += us - last_us; break; } }
    last_us = us; tk.CNT = us * 60; (void)t;
}
static void adv(uint32_t d) { us += d; world(); if (us - fed > max_gap) max_gap = us - fed; if (us > end_us) longjmp(out, 1); }

/* ---- board.c 的替身 ---- */
void wdt_feed(void) { fed = us; adv(50); }
uint32_t millis(void) { return us / 1000; }
void delay_ms(uint32_t t) { while (t--) { adv(1000); fed = us; } }
void DelayUs(uint32_t t) { adv(t); }
void board_init(void) { world(); }
int charging(void) { return vbus_ && chg; }
void chrg_pull(int v) { (void)v; }
uint16_t bat_mv(void) { return mv; }
uint8_t bat_pct(uint16_t m, int v) { (void)v; return m > 4100 ? 100 : (m - 3300) / 8; }
void board_sleep(int a)
{
    uint64_t t = us; int k = key, v = vbus_, f = field, m = accint;
    CHECK(!(R32_PB_OUT & PIN_LED_SDB), "睡眠时点阵没关"); sleeps++; asleep = 1;
    while (us - t < 60000000 && key == k && vbus_ == v && field == f && !(a && accint != m)) { fed = us; slept += 1000; adv(1000); }
    asleep = 0; fed = us;
}
void enter_iap(void) { iap = 1; longjmp(out, 2); }

/* ---- I2C 上的三颗芯片 ---- */
void i2c_on(void) { delay_ms(5); }
int i2c_write(uint8_t a, uint8_t r, const uint8_t *d, int n)
{
    int i; adv(25 * (n + 2));
    if (a == ADDR_LED) { if (!(R32_PB_OUT & PIN_LED_SDB)) CHECK(0, "点阵没使能就写"); if (r == 0xCF) { memset(ledr, 0, 256); return 1; } for (i = 0; i < n; i++) ledr[r + i] = d[i];
        if (r == 1) { int s = 0; for (i = 0; i < 128; i++) s += d[i]; led_frames++; if (s > led_peak) led_peak = s; } return 1; }
    if (a == ADDR_ACC) { for (i = 0; i < n; i++) acc[r + i] = d[i]; accint = 0; return 1; }
    if (a == ADDR_NFC) {
        if (field) bad_nfc++;                                            /* 手机在场时不许碰 */
        if (us < tag_busy) { CHECK(0, "标签还在写入就发下一条"); }
        if (r == 0) CHECK(d[0] == 0xAA, "会改掉标签的 I2C 地址 %02X", d[0]);
        CHECK(n == 16 && r < 0x38, "块 %d 长度 %d", r, n);
        memcpy(tag[r], d, 16); tag_busy = us + 5000; ee_wr++; return 1; }
    return 0;
}
int i2c_reg(uint8_t a, uint8_t r, uint8_t v) { return i2c_write(a, r, &v, 1); }
int i2c_read(uint8_t a, uint8_t r, uint8_t *d, int n, int gap)
{
    int i; adv(25 * (n + 3));
    if (a == ADDR_ACC) {
        if (r == 0x0F) { *d = 0x44; return 1; }
        if (r == 0x28) { double t = us / 1e6, x = motion == 2 ? 2 * sin(6.283 * 4 * t) : 0, g[3] = {x, .3 * x + gy / 1000., gz / 1000.};
            for (i = 0; i < 3; i++) { int16_t v = (int16_t)(g[i] * 8192) + rand() % 40; d[2 * i] = v & 0xFC; d[2 * i + 1] = v >> 8; } }
        accint = 0; world(); return 1; }
    if (a == ADDR_NFC) { CHECK(gap, "读标签要先停止再等 50 us"); if (field) bad_nfc++; memcpy(d, tag[r], n); if (!r) d[0] = 4; return us >= tag_busy; }
    return 0;
}

/* ---- 闪存、RTC、USB ---- */
void SYS_DisableAllIrq(uint32_t *p) { *p = 0; } void SYS_RecoverIrq(uint32_t p) { (void)p; }
uint32_t EEPROM_ERASE(uint32_t a, uint32_t n) { CHECK(a % 256 == 0 && a + n <= sizeof flash, "擦除 %u", a); memset(flash + a, 0xFF, n); adv(3000); return 0; }
uint32_t EEPROM_WRITE(uint32_t a, void *p, uint32_t n) { uint32_t i; for (i = 0; i < n; i++) flash[a + i] &= ((uint8_t *)p)[i]; adv(1000); return 0; }   /* 只能 1→0 */
uint32_t EEPROM_READ(uint32_t a, void *p, uint32_t n) { memcpy(p, flash + a, n); return 0; }
void GET_UNIQUE_ID(uint8_t *b) { memcpy(b, "\1\2\3\4\5\6\7\10", 8); }
uint32_t RTC_GetCycle32k(void) { return us * 32768 / 1000000; }
void RTC_InitTime(uint16_t y, uint16_t mo, uint16_t d, uint16_t h, uint16_t m, uint16_t s) { struct tm t = {.tm_year = y - 1900, .tm_mon = mo - 1, .tm_mday = d, .tm_hour = h, .tm_min = m, .tm_sec = s}; rtc0 = _mkgmtime(&t); rtc_us = us; }
void RTC_GetTime(uint16_t *y, uint16_t *mo, uint16_t *d, uint16_t *h, uint16_t *m, uint16_t *s) { time_t t = (rtc0 ? rtc0 : 1577836800) + (us - rtc_us) / 1000000; struct tm *g = gmtime(&t); *y = g->tm_year + 1900; *mo = g->tm_mon + 1; *d = g->tm_mday; *h = g->tm_hour; *m = g->tm_min; *s = g->tm_sec; }
static int up;
void usb_on(void) { up = 1; } void usb_off(void) { up = 0; } void usb_poll(void) {}
int usb_active(void) { return up && pc; }
char *usb_line(void) { static char b[256]; if (!line || !up) return NULL; strcpy(b, line); line = NULL; return b; }
void usb_print(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(reply + strlen(reply), sizeof reply - strlen(reply), f, a); va_end(a); }

/* ---- 场景 ---- */
static cast_t saved;
static void at(uint32_t ms, char w, int v, const char *s) { ev[nev].ms = ms; ev[nev].what = w; ev[nev].v = v; ev[nev].s = s; nev++; }
static void begin(void) { nev = iev = key = vbus_ = field = motion = pc = iap = sleeps = led_frames = led_peak = bad_nfc = ee_wr = 0; mv = 3900; chg = 1; us = fed = last_us = lit_us = slept = 0; tag_busy = drdy = 0; accint = 0; line = NULL; reply[0] = 0; R32_PB_OUT = 0; memset(acc, 0, 64); }
static void shake_at(uint32_t t) { at(t, 'm', 1, 0); at(t + 800, 'm', 2, 0); at(t + 2600, 'm', 0, 0); }
static void run_ms(uint32_t ms) { end_us = ms * 1000ull; if (!setjmp(out)) app_main(); }
static const char *link_(void) { static char b[300]; int n = tag[1][4]; const uint8_t *p = (uint8_t *)tag + 16; if (p[0] != 3 || !p[1] || p[5] != 'U') return ""; memcpy(b, p[6] == 4 ? "https://" : "?", 9); memcpy(b + strlen(b), p + 7, n - 1); b[8 + n - 1] = 0; return b; }
/* 每个场景在新进程里跑（main.c 里有静态变量），闪存、标签、RTC 从文件接着用 */
static void persist(const char *f, int save) { FILE *p = fopen(f, save ? "wb" : "rb"); if (!p) { memset(flash, 0xFF, sizeof flash); return; }
    void *a[] = {flash, tag, &rtc0, &R8_GLOB_RESET_KEEP, &saved}; size_t n[] = {sizeof flash, sizeof tag, sizeof rtc0, 1, sizeof saved}; int i; for (i = 0; i < 5; i++) { if (save) fwrite(a[i], n[i], 1, p); else if (!fread(a[i], n[i], 1, p)) break; } fclose(p); }

int main(int c, char **v)
{
    int k = atoi(v[1]); const char *url = "https://example.org/m"; char want[128], q[64]; (void)c; (void)casts_lit;
    if (k != 1) persist(v[2], 0); else memset(flash, 0xFF, sizeof flash);
    if (k == 9) R8_GLOB_RESET_KEEP = 0;                                 /* 断电 */
    begin(); srand(k); end_us = ~0ull;                                   /* 准备阶段不计时 */
    switch (k) {
    case 1: puts("1 首次上电：没校时，拿起没摇；再拿起摇一次；短按"); at(5000, 'm', 1, 0); at(5200, 'm', 0, 0); shake_at(30000); at(70000, 'k', 1, 0); at(70120, 'k', 0, 0); run_ms(90000);
        CHECK(has_last && !last_cast.has_time && !last_cast.timed, "应为纯随机卦"); CHECK(tag[0][12] == 0xE1 && tag[0][14] == 0x6D, "CC 没写"); CHECK(tag[1][5] == 'T', "没网址时应为文字记录");
        CHECK(slept > 50e6 && lit_us > 20e6, "睡 %.1f s 亮 %.1f s", slept / 1e6, lit_us / 1e6); break;
    case 2: puts("2 插电脑：查询、设网址、校时、自检；插着时摇动不响应"); at(1000, 'v', 1, 0); at(1000, 'p', 1, 0); at(2000, 'l', 0, "?"); at(2100, 'l', 0, "U https://example.org/m"); at(2200, 'l', 0, "T 2027 2 6 8 30 0"); at(2300, 'l', 0, "I"); at(2400, 'l', 0, "U http://bad"); at(2500, 'l', 0, "T 2027 2 30 8 30 0"); at(2600, 'l', 0, "zz"); shake_at(4000); shake_at(20000); at(40000, 'v', 0, 0); run_ms(50000);
        printf("%s", reply); CHECK(!strcmp(cfg.url, url), "网址"); CHECK(cfg.sync, "校时"); CHECK(!strstr(reply, "失败") && strstr(reply, "\"nfc\":1") && strstr(reply, "ERR 网址") && strstr(reply, "ERR 时间"), "回答");
        CHECK(lit_us > 9e6 && lit_us < 12e6, "电量应亮约 10 s，实际 %.1f", lit_us / 1e6); CHECK(!strncmp(link_(), url, strlen(url)), "换网址后标签应重写: %s", link_()); break;
    case 3: puts("3 校时后摇一次：链接带时间和随机数；当天是正月初一，先放烟花"); shake_at(3000); run_ms(40000);
        CHECK(last_cast.has_time && last_cast.t.branch == 8 && last_cast.t.month == 1 && last_cast.t.day == 1 && last_cast.t.hour == 5, "农历 %d %d %d %d", last_cast.t.branch, last_cast.t.month, last_cast.t.day, last_cast.t.hour);
        cast_query(&last_cast, q, sizeof q); snprintf(want, sizeof want, "%s#%s", url, q); printf("  %s\n", link_()); CHECK(!strcmp(want, link_()), "链接不符"); CHECK(slept > 14e6, "没及时睡 %.1f", slept / 1e6); CHECK(lit_us > 19e6 && lit_us < 20.5e6, "亮 %.1f s", lit_us / 1e6); break;
    case 4: puts("4 短按 = 时间起卦；长按 = 重放；显示中短按 = 熄灭"); at(1000, 'k', 1, 0); at(1100, 'k', 0, 0); at(3000, 'k', 1, 0); at(3100, 'k', 0, 0); at(20000, 'k', 1, 0); at(21500, 'k', 0, 0); run_ms(45000);
        CHECK(last_cast.timed && last_cast.has_time, "应为时间卦"); CHECK(lit_us > 11e6 && lit_us < 13e6, "第一次 2 s 后熄灭 + 重放约 10 s，实际 %.1f", lit_us / 1e6); CHECK(!strstr(link_(), "&r="), "时间卦不应有随机数"); break;
    case 5: puts("5 手机贴着时摇：等手机离开才写标签；一直贴着不反复亮"); at(2500, 'f', 1, 0); shake_at(3000); at(60000, 'f', 0, 0); run_ms(70000);
        CHECK(!bad_nfc, "手机在场时访问了标签 %d 次", bad_nfc); cast_query(&last_cast, q, sizeof q); CHECK(strstr(link_(), q), "离开后没写成: %s", link_()); CHECK(slept > 30e6, "只睡了 %.1f s", slept / 1e6); break;
    case 6: puts("6 睡着时手机碰一下：重放上一卦，只放一次"); at(3000, 'f', 1, 0); at(3200, 'f', 0, 0); at(30000, 'f', 1, 0); at(55000, 'f', 0, 0); run_ms(70000);
        CHECK(lit_us > 19e6 && lit_us < 21.5e6, "应重放两次共约 20 s，实际 %.1f", lit_us / 1e6); CHECK(!bad_nfc && !ee_wr, "不该写标签"); break;
    case 7: puts("7 插充电头（没有电脑）：显示电量后睡；按键仍可用；按住按键再插 = 升级"); at(1000, 'v', 1, 0); shake_at(5000); shake_at(30000); at(50000, 'k', 1, 0); at(50100, 'k', 0, 0); at(80000, 'v', 0, 0); at(85000, 'k', 1, 0); at(85300, 'v', 1, 0); run_ms(90000);
        CHECK(iap, "没有进入升级"); CHECK(lit_us > 21e6 && lit_us < 25e6, "电量 10 s + 时间卦 12.5 s，实际 %.1f", lit_us / 1e6); CHECK(slept > 40e6, "充电时没有睡 %.1f", slept / 1e6); break;
    case 8: puts("8 低电量闪图标；极低不亮灯但卦照写"); at(0, 'b', 3500, 0); shake_at(1000); at(30000, 'b', 3300, 0); shake_at(31000); at(40000, 'k', 1, 0); at(40100, 'k', 0, 0); run_ms(60000);
        CHECK(lit_us > 15e6 && lit_us < 18e6, "亮 %.1f s", lit_us / 1e6); CHECK(last_cast.timed, "极低电量按键仍应起卦"); cast_query(&last_cast, q, sizeof q); CHECK(strstr(link_(), q), "链接"); break;
    case 9: puts("9 断过电：时间作废；连起 20 卦后最后一卦能读回"); { int i; for (i = 0; i < 20; i++) shake_at(5000 + i * 20000); } run_ms(410000);
        CHECK(!cfg.sync && !last_cast.has_time, "时间应作废"); saved = last_cast; CHECK(!strcmp(cfg.url, url), "网址应保留"); break;
    case 11: case 12: puts(k == 11 ? "11 下下签倒过来：否极泰来" : "12 下下签没倒过来：正常结束"); { int i; uint8_t r[3]; store_load(); for (i = 0; i < 240; i++) { r[0] = i; r[1] = i / 3; r[2] = i / 7; meihua_cast(NULL, r, &last_cast); if (last_cast.grade == GRADE_XIAXIA) break; } CHECK(i < 240, "找不到下下签"); store_cast(); us = fed = last_us = max_gap = 0; }
        at(500, 'g', 800, 0); at(1000, 'k', 1, 0); at(2200, 'k', 0, 0); if (k == 11) at(10500, 'g', -800, 0); run_ms(30000);     /* 长按重放，从本卦开始 */
        if (k == 11) CHECK(lit_us > 12.4e6 && lit_us < 13.4e6, "亮 %.1f s", lit_us / 1e6); else CHECK(lit_us > 12.7e6 && lit_us < 13.5e6, "亮 %.1f s", lit_us / 1e6);
        CHECK(slept > 8e6, "没睡 %.1f", slept / 1e6); break;
    case 13: puts("13 一分钟内连摇三次：第三次先摇头；第四次隔久了不摇头"); shake_at(1000); shake_at(18500); shake_at(36000); shake_at(130000); run_ms(170000);
        CHECK(lit_us > 4 * 15.4e6 + 1.6e6 && lit_us < 4 * 15.7e6 + 2.1e6, "亮 %.2f s", lit_us / 1e6); break;
    case 14: puts("14 正月初一：第一签放烟花，第二签不放"); { uint16_t d = 6; store_load(); RTC_InitTime(2027, 2, d, 9, 0, 0); cfg.sync = 1; store_cfg(); memset(&last_cast, 0, sizeof last_cast); store_cast(); us = fed = last_us = max_gap = 0; } R8_GLOB_RESET_KEEP = KEEP_RUNNING; at(1000, 'k', 1, 0); at(1100, 'k', 0, 0); at(40000, 'k', 1, 0); at(40100, 'k', 0, 0); run_ms(70000);
        CHECK(last_cast.t.month == 1 && last_cast.t.day == 1, "日期"); CHECK(lit_us > 29.1e6 && lit_us < 29.8e6, "亮 %.2f s，应为 4.4 + 12.5 × 2", lit_us / 1e6); break;
    case 10: puts("10 重启后读回第 9 项的最后一卦"); run_ms(1000); CHECK(has_last && !memcmp(&saved, &last_cast, sizeof saved), "不一致"); break;
    }
    CHECK(max_gap < 400000, "最长 %.0f ms 没喂狗", max_gap / 1e3);
    persist(v[2], 1);
    if (fails) printf("  %d 处失败\n", fails); else printf("  通过（亮 %.1f s，睡 %.1f s，最长 %.0f ms 没喂狗）\n", lit_us / 1e6, slept / 1e6, max_gap / 1e3);
    return fails != 0;
}
