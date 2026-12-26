/*
 * 梅花签主程序
 *
 *   拿起            → 微亮梅花，等摇动；8 s 没摇就睡
 *   摇              → 随机数 + 当前时间起卦：成卦 → 本 → 互 → 变 → 签等
 *   （彩蛋：一分钟内摇第 3 次先摇头；正月初一第一签先放烟花；“下下签”倒过来变“上上”）
 *   短按            → 只用时间起卦（没校过时间则闪钟面）；显示中短按 = 熄灭
 *   长按 1 s        → 重放上一卦
 *   手机碰一下      → 手机弹出结果网页，签上重放上一卦
 *   插 USB          → 显示电量 10 s；插着时不响应摇动；电脑可用网页校时
 *   按住按键插 USB  → 进入升级
 */
#include "board.h"
#include "i2c.h"
#include "led.h"
#include "acc.h"
#include "nfc.h"
#include "usb.h"
#include "store.h"
#include "noise.h"
#include "../../core/rng.h"
#include "../../core/shake.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { M_OFF, M_WAIT, M_SHAKE, M_CAST, M_LINGER, M_NOTIME, M_BATT, M_LOWBAT, M_TEST, M_INTRO, M_FLIP };
enum { INTRO_FACE, INTRO_NEWYEAR };
static const shake_cfg_t SHAKE_CFG = {SHAKE_THS_MG, SHAKE_PEAKS, SHAKE_WINDOW_MS, SHAKE_END_MS, SHAKE_MIN_MS, SHAKE_MAX_MS};
static uint8_t  mode, vbus, sampling, wake_ths = WAKE_THS_MIN, idle_wakes;
static uint32_t t0, frame_t, seed;
static uint8_t  intro, flip_ready;          /* 起卦前的彩蛋；正在等人把签倒过来 */
static int32_t  g0[2];                      /* “下下”刚出来时，板面内两个方向的重力 */
static uint16_t bat;
static shake_t  shake;

/* ---------- 时间 ---------- */
typedef struct { uint16_t y, mo, d, h, mi, s; } tm_t;

static uint32_t to_sec(const tm_t *t)       /* 自 2020-01-01 起的秒数 */
{
    static const uint16_t cum[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    uint32_t y = t->y - 2020, d = y * 365 + (y + 3) / 4 + cum[t->mo - 1] + t->d - 1;    /* 到 2099 年都成立 */
    if (t->mo > 2 && t->y % 4 == 0) d++;
    return ((d * 24 + t->h) * 60 + t->mi) * 60 + t->s;
}
static void rtc_read(tm_t *t)
{
    tm_t u;
    int i;
    RTC_GetTime(&t->y, &t->mo, &t->d, &t->h, &t->mi, &t->s);
    for (i = 0; i < 4; i++) {               /* 三个计数器分开读，连续两次一致才算数 */
        RTC_GetTime(&u.y, &u.mo, &u.d, &u.h, &u.mi, &u.s);
        if (!memcmp(t, &u, sizeof u)) return;
        *t = u;
    }
}
static uint32_t casts_t[AGAIN_N - 1];       /* 最近几次摇卦的时刻（秒） */
static uint8_t  casts_n;

static int time_now(lunar_t *l)             /* 时间有效时返回 1 */
{
    tm_t t;
    if (!cfg.sync) return 0;
    rtc_read(&t);
    return to_sec(&t) >= cfg.sync && lunar_from_solar(t.y, t.mo, t.d, t.h, l);
}

/* ---------- 画面切换 ---------- */
static void enter(uint8_t m, uint32_t skip)
{
    int lit = m != M_OFF && m != M_LINGER, want;

    if (lit && !vbus && bat < BAT_CUT_MV) { lit = 0; if (m != M_WAIT && m != M_SHAKE) m = M_OFF; }    /* 不点灯，但还能摇 */
    want = (m == M_WAIT || m == M_SHAKE || m == M_LINGER) && !vbus;
    mode = m;
    t0 = millis() - skip;
    frame_t = millis() - 100;
    if (want) { if (!sampling) acc_sample_mode(); if (m != M_SHAKE) shake_reset(&shake); }
    sampling = want;
    flip_ready = 0;
    if (lit) led_on(); else led_off();
}

/* 用 RTC 算间隔（没校过时也在走，睡着时也走）；校时后重新数 */
static int too_often(void)
{
    tm_t t;
    uint32_t now;
    int i;
    rtc_read(&t);
    now = to_sec(&t);
    if (casts_n == AGAIN_N - 1 && now - casts_t[0] < AGAIN_S) { casts_n = 0; return 1; }     /* 摇过头后重新数 */
    if (casts_n < AGAIN_N - 1) casts_t[casts_n++] = now;
    else { for (i = 1; i < casts_n; i++) casts_t[i - 1] = casts_t[i]; casts_t[casts_n - 1] = now; }
    return 0;
}

static void do_cast(int random)
{
    lunar_t l;
    uint8_t r[3];
    int ok = time_now(&l), first, again;

    if (!random && !ok) { enter(M_NOTIME, 0); return; }
    first = ok && l.month == 1 && l.day == 1 && !l.leap &&
            !(has_last && last_cast.has_time && last_cast.t.year == l.year && last_cast.t.month == 1 && last_cast.t.day == 1);
    again = random && too_often();
    if (random) { noise_mix(); rng_draw(r); }
    meihua_cast(ok ? &l : NULL, random ? r : NULL, &last_cast);
    has_last = 1;
    idle_wakes = 0;
    wake_ths = WAKE_THS_MIN;
    intro = first ? INTRO_NEWYEAR : INTRO_FACE;
    enter(first || again ? M_INTRO : M_CAST, 0);
    store_cast();
    nfc_set(cfg.url, &last_cast);
}

static void replay(void)
{
    if (has_last) enter(M_CAST, ANIM_BEN);
}

static void cast_done(void)
{
    bat = bat_mv();
    enter(vbus ? M_OFF : bat < BAT_LOW_MV ? M_LOWBAT : M_LINGER, 0);
}

/* “下下”停留期间打开加速度计，记下当时的朝向 */
static uint32_t hold_xiaxia(uint32_t t)
{
    if (last_cast.grade != GRADE_XIAXIA || vbus || t < ANIM_GRADE + 400) return t;
    if (!sampling) { acc_sample_mode(); sampling = 1; g0[0] = g0[1] = 0; flip_ready = 1; }
    return t < ANIM_GRADE + 400 + XIAXIA_HOLD_MS ? ANIM_GRADE + 400 : t - XIAXIA_HOLD_MS;
}

static void render(void)
{
    fb_t fb;
    uint32_t now = millis(), t = now - t0;     /* 必须现取：t0 可能刚在本轮里更新 */
    int i;

    if (now - frame_t < 20) return;
    frame_t = now;
    switch (mode) {
    case M_WAIT:   anim_wait(t, fb); if (t >= WAIT_MS) { idle_wakes++; enter(M_OFF, 0); return; } break;
    case M_SHAKE:
        anim_noise(t, seed, fb);
        if (t >= SHAKE_MAX_MS + 1000) { do_cast(1); return; }           /* 加速度计中途没了回应：别一直亮着 */
        break;
    case M_CAST:
        t = hold_xiaxia(t);
        anim_cast(&last_cast, t, fb);
        if (t >= ANIM_END) { cast_done(); return; }
        break;
    case M_FLIP:   anim_flip(t, fb); if (t >= ANIM_FLIP_MS) { cast_done(); return; } break;
    case M_INTRO:
        if (intro == INTRO_NEWYEAR) anim_newyear(last_cast.t.branch, t, fb); else anim_face(t, fb);
        if (t >= (intro == INTRO_NEWYEAR ? ANIM_NEWYEAR_MS : ANIM_FACE_MS)) { enter(M_CAST, 0); return; }
        break;
    case M_LINGER: if (t >= LINGER_MS) enter(M_OFF, 0); return;
    case M_NOTIME: anim_notime(t, fb); if (t >= ANIM_NOTIME_MS) { enter(M_OFF, 0); return; } break;
    case M_LOWBAT: anim_lowbat(t, fb); if (t >= ANIM_LOWBAT_MS) { enter(M_LINGER, 0); return; } break;
    case M_BATT:
        if (t % 1000 < 20) bat = bat_mv();
        anim_battery(t, bat_pct(bat, vbus), vbus && charging(), fb);
        if (t >= USB_BATT_MS) { enter(M_OFF, 0); return; }
        break;
    case M_TEST:                            /* 全亮 2 s，再逐行、逐列扫 */
        memset(fb, 0, sizeof fb);
        for (i = 0; i < 128; i++)
            if (t < 2000 || (t < 5200 ? (t - 2000) / 200 == (uint32_t)i / 8 : (t - 5200) / 300 == (uint32_t)i % 8)) fb[i / 8][i % 8] = 200;
        if (t >= 7600) { enter(M_OFF, 0); return; }
        break;
    default: return;
    }
    led_show(fb);
}

/* ---------- 输入 ---------- */
static void poll_motion(uint32_t now)
{
    int16_t a[3];
    uint32_t raw;

    if (!sampling || !acc_int()) return;
    rng_mix(ticks());                       /* 加速度计用自己的时钟，到达时刻带抖动 */
    if (!acc_read(a, &raw)) return;
    rng_mix(raw);
    if (mode == M_CAST) {                   /* 只看有没有倒过来，不认摇动 */
        int32_t d;
        if (!flip_ready) return;
        if (a[0] * a[0] + a[1] * a[1] < FLIP_MG * FLIP_MG) { flip_ready = 1; return; }       /* 放平了：重新数 */
        if (!g0[0] && !g0[1]) { g0[0] = a[0]; g0[1] = a[1]; return; }
        d = g0[0] * a[0] + g0[1] * a[1];
        if (d < -FLIP_MG * FLIP_MG) { if (++flip_ready > 20) enter(M_FLIP, 0); }     /* 连续约 0.2 s 才算 */
        else flip_ready = 1;
        return;
    }
    switch (shake_feed(&shake, &SHAKE_CFG, a, now)) {
    case SHAKE_START: seed = raw ^ ticks(); enter(M_SHAKE, 0); break;
    case SHAKE_DONE:  do_cast(1); break;
    }
}

static uint8_t down;                       /* 去抖后的按键状态 */
static void poll_key(uint32_t now)
{
    static uint32_t t_down, t_edge;
    static uint8_t lng;
    int k = key_down();

    if (k != down && now - t_edge >= 20) {
        t_edge = now;
        down = k;
        rng_mix(ticks());
        if (k) { t_down = now; lng = 0; }
        else if (!lng) {
            if (mode == M_CAST || mode == M_INTRO || mode == M_FLIP || mode == M_NOTIME || mode == M_TEST) enter(vbus ? M_OFF : M_LINGER, 0);
            else if (mode != M_SHAKE) do_cast(0);
        }
    }
    if (down && !lng && now - t_down >= KEY_LONG_MS) { lng = 1; replay(); }
}

static uint8_t field_on, field_due;        /* 手机在场；已靠近、等着重放 */
static void poll_field(uint32_t now)        /* 等手机读完再重放；一次靠近只重放一次 */
{
    static uint32_t t_on;
    int f = nfc_field();
    if (f && !field_on) { t_on = now; field_due = 1; }
    field_on = f;
    if (field_due && now - t_on >= NFC_SHOW_DELAY_MS) {
        field_due = 0;
        if (mode != M_CAST && mode != M_SHAKE && mode != M_INTRO && mode != M_FLIP) replay();
    }
}

static void poll_vbus(void)
{
    int v = vbus_on();
    if (v == vbus) return;
    delay_ms(30);
    if (vbus_on() != v) return;
    vbus = v;
    chrg_pull(v);
    if (v) {
        if (key_down()) {                   /* 按住按键插 USB：显示箭头，松手后进入升级 */
            fb_t fb;
            led_on();
            anim_upgrade(fb);
            led_show(fb);
            enter_iap();
        }
        usb_on();
        bat = bat_mv();
        enter(M_BATT, 0);
    } else {
        usb_off();
        bat = bat_mv();
        if (mode == M_BATT || (bat < BAT_CUT_MV && mode != M_OFF && mode != M_LINGER)) enter(M_OFF, 0);
    }
}

/* ---------- 电脑命令：一行一条，回答也是一行 ---------- */
static void command(char *s)
{
    char q[64] = "";
    tm_t t;
    lunar_t l;
    int v[6], i;

    switch (s[0]) {
    case '?':
        rtc_read(&t);
        if (has_last) cast_query(&last_cast, q, sizeof q);
        bat = bat_mv();
        usb_print("{\"fw\":\"%s\",\"time\":\"%04d-%02d-%02dT%02d:%02d:%02d\",\"valid\":%d,\"bat\":%d,\"pct\":%d,\"chg\":%d,\"last\":\"%s\",\"url\":\"%s\"}\n",
                  FW_VERSION, t.y, t.mo, t.d, t.h, t.mi, t.s, time_now(&l), bat, bat_pct(bat, vbus), charging(), q, cfg.url);
        break;
    case 'T':                               /* T 2027 2 6 8 30 0 */
        for (i = 0, s++; i < 6; i++) {      /* 六个数一个不能少，后面也不能有别的东西 */
            char *e;
            v[i] = strtol(s, &e, 10);
            if (*s != ' ' || e == s || (i == 5 && e[strspn(e, " ")])) v[0] = -1;
            if (e == s) break;
            s = e;
        }
        if (i < 6) { usb_print("ERR 时间不对\n"); break; }
        t = (tm_t){v[0], v[1], v[2], v[3], v[4], v[5]};
        {
            if (v[4] < 0 || v[4] > 59 || v[5] < 0 || v[5] > 59 || v[0] < 2025 || v[0] > 2060 || v[1] < 0 || v[1] > 12 || v[2] < 0 || v[2] > 31 ||
                v[3] < 0 || v[3] > 23 || !lunar_from_solar(t.y, t.mo, t.d, t.h, &l)) { usb_print("ERR 时间不对\n"); break; }
        }
        if (!x32k_ok()) {                   /* 先确认 32.768 kHz 晶振在走，否则设置函数会一直等 */ usb_print("ERR 32K 晶振没有起振\n"); break; }
        RTC_InitTime(t.y, t.mo, t.d, t.h, t.mi, t.s);
        cfg.sync = to_sec(&t);
        casts_n = 0;
        usb_print(store_cfg() ? "OK\n" : "ERR 保存失败\n");
        break;
    case 'U':                               /* U https://…  设置网页地址；只有 U 则清空 */
        s += s[1] == ' ' ? 2 : 1;
        s[strcspn(s, "#")] = 0;             /* 复制来的结果网址：# 后面的旧卦去掉 */
        for (i = 0; s[i] > ' ' && s[i] < 127 && s[i] != '"' && s[i] != '\\'; i++);
        if (s[i] || (i && (strncmp(s, "https://", 8) || i < 12 || i > URL_MAX + 8))) { usb_print("ERR 网址要以 https:// 开头，最长 %d 个字符\n", URL_MAX + 8); break; }
        {
            static cfg_t old;
            old = cfg;
            memset(cfg.url, 0, sizeof cfg.url);
            memcpy(cfg.url, s, i);
            if (!store_cfg()) { cfg = old; usb_print("ERR 保存失败\n"); break; }
        }
        usb_print("OK\n");
        if (has_last) nfc_set(cfg.url, &last_cast);
        break;
    case 'I':                               /* 自检：三颗 I2C 芯片、32K 晶振 */
        i = x32k_ok();
        noise_mix();
        led_on();
        usb_print("{\"led\":%d,\"acc\":%d,\"nfc\":%d,\"field\":%d,\"x32k\":%d,\"key\":%d,\"rnd\":%d,\"bat\":%d}\n",
                  led_present(), acc_present(), nfc_present(), nfc_field(), i, key_down(), noise_ok(), bat_mv());
        if (mode == M_OFF) led_off();
        break;
    case 'R':                               /* 看 ADC 噪声够不够：top 越小越随机，每个样本的熵 = -log2(top/n) */
        for (i = 0; i < 2; i++) {
            noise_t z;
            noise_stat(&z, i);
            usb_print("%s{\"src\":\"%s\",\"n\":%d,\"min\":%d,\"max\":%d,\"top\":%d}%s", i ? "," : "[", i ? "bat" : "temp", z.n, z.min, z.max, z.top, i ? "]\n" : "");
        }
        break;
    case 'D': enter(M_TEST, 0); usb_print("OK\n"); break;
    case 'B': {                             /* 进入升级 */
        fb_t fb;
        led_on();
        anim_upgrade(fb);
        led_show(fb);
        usb_off();
        delay_ms(100);
        enter_iap();
        break;
    }
    default: usb_print("ERR 未知命令\n");
    }
}

/* ---------- 睡眠 ---------- */
static void go_sleep(void)
{
    int moved = 0;

    led_off();
    usb_off();
    if (idle_wakes >= WAKE_FALSE_N) { idle_wakes = 0; if (wake_ths < WAKE_THS_MAX) wake_ths++; }
    sampling = 0;
    if (vbus) acc_power_down();
    else {                                  /* 等加速度计的滤波器稳定，再清掉切换时的误报；这期间照样看着其他信号 */
        uint32_t t = millis();
        acc_wake_mode(wake_ths);
        while (millis() - t < 250) {
            if (key_down() || vbus_on() != vbus || (nfc_field() && !field_on)) { i2c_on(); return; }
            wdt_feed();
        }
        acc_wake_clear();
    }
    /* 先看引脚再睡：信号若在入睡前已经到了，就直接处理 */
    while (1) {
        moved = !vbus && acc_int();
        if (moved || key_down() || vbus_on() != vbus) break;
        if (nfc_field()) { if (!field_on) break; }          /* 手机刚靠近；一直贴着的不算 */
        else if (field_on) {
            field_on = 0;
            if (nfc_pending()) break;                       /* 手机走了，补写刚才没写成的链接 */
        }
        board_sleep(!vbus, vbus, field_on);
        if (cfg.sync && !x32k_used()) { cfg.sync = 0; store_cfg(); }        /* 晶振停了，时间不可信 */
    }
    i2c_on();
    rng_mix(ticks());
    bat = bat_mv();
    if (moved && !key_down() && !nfc_field()) enter(M_WAIT, 0);
}

int main(void)
{
    uint8_t id[8];
    uint8_t keep;
    char *s;

    board_init();
    keep = R8_GLOB_RESET_KEEP;
    R8_GLOB_RESET_KEEP = KEEP_RUNNING;
    store_load();
    if (keep != KEEP_RUNNING && cfg.sync) { cfg.sync = 0; store_cfg(); }    /* 断过电，时间作废 */
    GET_UNIQUE_ID(id);
    rng_mix(id[0] | id[1] << 8 | id[2] << 16 | (uint32_t)id[3] << 24);
    rng_mix(id[4] | id[5] << 8 | id[6] << 16 | (uint32_t)id[7] << 24);
    i2c_on();
    acc_power_down();
    bat = bat_mv();
    rng_mix(bat ^ ticks());
    noise_mix();
    if (has_last) nfc_restore(cfg.url, &last_cast);
    if (keep != KEEP_RUNNING && !vbus_on()) enter(M_BATT, USB_BATT_MS - 3000);  /* 刚接上电池：亮 3 s 电量，表示活着 */

    while (1) {
        uint32_t now;
        wdt_feed();
        usb_poll();
        if ((s = usb_line())) command(s);
        poll_vbus();
        now = millis();
        poll_key(now);
        poll_field(now);
        poll_motion(now);
        nfc_poll();
        render();
        if (mode == M_OFF && !down && !key_down() && !field_due && !nfc_busy() && (!vbus || (millis() - t0 > 3000 && !usb_active())))
            go_sleep();
    }
}
