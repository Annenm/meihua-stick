#include "board.h"
#include "noise.h"
#include "../../core/rng.h"
#include <string.h>

/* 两个来源：芯片内部温度传感器、电池分压脚。只取它们最低几位的热噪声，读数本身是多少无所谓。
 * 每个样本连同转换结束时的计数一起混进去；加速度计的噪声和到达时刻在 main.c 里另外混入，
 * 所以 ADC 就算卡住，结果也不会变成固定的。 */
#define N_EACH  512
static uint8_t alive;

static void source(int bat)
{
    if (bat) { ADC_ExtSingleChSampInit(SampleFreq_3_2, ADC_PGA_1_2); ADC_ChannelCfg(13); }
    else ADC_InterTSSampInit();
    DelayUs(100);                       /* 等传感器和缓冲稳定 */
    ADC_ExcutSingleConver();
}
static void off(void)
{
    ADC_DisableTSPower();
    R8_ADC_CFG &= ~RB_ADC_POWER_ON;
    wdt_feed();
}

void noise_mix(void)
{
    int s, i, moved = 0;
    for (s = 0; s < 2; s++) {
        uint16_t v, last = 0;
        source(s);
        for (i = 0; i < N_EACH; i++) {
            v = ADC_ExcutSingleConver();
            moved += i && v != last;
            last = v;
            rng_mix((uint32_t)v << 20 ^ ticks());
        }
        wdt_feed();
    }
    off();
    alive = moved >= N_EACH / 16;
}

int noise_ok(void) { return alive; }

void noise_stat(noise_t *t, int bat)
{
    static uint16_t cnt[64];            /* 以第一个读数为中心的直方图 */
    uint16_t base = 0;
    int i;
    memset(cnt, 0, sizeof cnt);
    t->n = 4096; t->min = 0xFFFF; t->max = t->top = 0;
    source(bat);
    for (i = 0; i < t->n; i++) {
        uint16_t v = ADC_ExcutSingleConver(), k;
        if (!i) base = v - 32;
        if (v < t->min) t->min = v;
        if (v > t->max) t->max = v;
        k = v - base;
        if (k < 64 && ++cnt[k] > t->top) t->top = cnt[k];
        if (!(i & 255)) wdt_feed();
    }
    off();
}
