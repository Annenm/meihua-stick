/* 睡眠定时器：跑真正的 board.c，让唤醒信号在每一个可能的时刻到来，检查都能很快醒来 */
#include <stdio.h>
#include <string.h>
#include "CH59x_common.h"
#define GPIO_Pin_All 0xFFFFFFFFu
#define GPIO_Pin_23 (1u<<23)
enum { GPIO_ModeIN_PD, GPIO_ModeIN_PU, GPIO_ModeIN_Floating, GPIO_ModeOut_PP_5mA, ENABLE = 1, CLK_SOURCE_PLL_60MHz = 0, HSECap_12p = 0, LSECap_21p = 0, LSE_RCur_100 = 0, LSE_RCur_200 = 0, DISABLE = 0, Clk32K_LSE = 1, Clk32K_LSI = 0, SampleFreq_3_2 = 0, ADC_PGA_1_2 = 0, HSE_RCur_100 = 0, Long_Delay = 0 };
enum { GPIO_A_IRQn, GPIO_B_IRQn, RTC_IRQn };
#define SysTick_CTLR_STCLK 0
#define SysTick_CTLR_STE 0
#define RB_CLK_OSC32K_XT 4
#define RB_ADC_POWER_ON 1
#define RB_RTC_TMR_CLR 0x10
#define RB_RTC_TRIG_CLR 0x20
#define RB_RTC_TRIG_EN 0x20
#define RB_SLP_GPIO_WAKE 0
#define RB_SLP_RTC_WAKE 0
#define RB_PWR_RAM2K 0
#define RB_PWR_RAM24K 0
#define RB_PWR_EXTEND 0
#define RB_XT_PRE_EN 0
uint32_t R32_PA_PIN, R32_PB_PIN; uint8_t R8_GLOB_RESET_KEEP;
/* CLR 寄存器写 1 立即清对应的 OUT 位；这里在下一次访问时补上 */
static uint32_t oa, ob, ca, cb;
static uint32_t *pa(int clr) { oa &= ~ca; ca = 0; return clr ? &ca : &oa; }
static uint32_t *pb(int clr) { ob &= ~cb; cb = 0; return clr ? &cb : &ob; }
#define R32_PA_OUT (*pa(0))
#define R32_PA_CLR (*pa(1))
#define R32_PB_OUT (*pb(0))
#define R32_PB_CLR (*pb(1))
static uint32_t R32_PIN_CONFIG2, R32_RTC_TRIG, cnt32; static uint16_t R16_PA_INT_IF, R16_PB_INT_IF, R16_PA_INT_MODE, R16_PB_INT_MODE, R16_PA_INT_EN, R16_PB_INT_EN;
static uint8_t R8_CK32K_CONFIG, R8_ADC_CFG, R8_RTC_FLAG_CTRL, R8_RTC_MODE_CTRL, en[3]; static int lse_ok = 1, lsi_on;
static struct { uint64_t CNT; uint32_t CTLR; } st; 
#define SysTick (&st)
#define mock_tick int
static void step(void);
#define R32_RTC_CNT_32K cnt32
#define HSECFG_Capacitance(a) ((void)0)
#define SetSysClock(a) ((void)0)
#define GPIOA_ModeCfg(a, b) step()
#define GPIOB_ModeCfg(a, b) step()
#define GPIOA_ResetBits(a) step()
#define GPIOB_ResetBits(a) step()
#define WWDG_SetCounter(a) step()
#define WWDG_ResetCfg(a) ((void)0)
#define LSECFG_Capacitance(a) ((void)0)
#define LClk32K_Cfg(a, b) ((void)0)
#define LSECFG_Current(a) ((void)0)
#define LClk32K_Select(a) (lsi_on = !(a), R8_CK32K_CONFIG = (a) ? RB_CLK_OSC32K_XT : 0)
#define ADC_ExtSingleChSampInit(a, b) ((void)0)
#define ADC_ChannelCfg(a) ((void)0)
#define ADC_DataCalib_Rough() 0
#define ADC_ExcutSingleConver() 0
#define PWR_PeriphWakeUpCfg(a, b, c) step()
#define PFIC_EnableIRQ(i) (en[i] = 1, step())
#define PFIC_DisableIRQ(i) (en[i] = 0)
#define PFIC_ClearPendingIRQ(i) step()
#define sys_safe_access_enable() ((void)0)
#define sys_safe_access_disable() ((void)0)
#define HSECFG_Current(a) ((void)0)
#define SYS_ResetExecute() ((void)0)
static void LowPower_Sleep(int);
#include "../app/src/board.c"

static int n, hit, what, fails, slept_ms, in_isr;
#define CHECK(c, ...) do { if (!(c) && fails++ < 20) { printf("失败: "); printf(__VA_ARGS__); puts(""); } } while (0)
/* 电平中断：开着、且引脚等于 aim() 设的极性就触发 */
static int due(uint32_t out, uint32_t pin, uint32_t m) { return !!(out & m) == !!(pin & m); }
static int isr(void)
{
    int r = 0;
    if (in_isr) return 0;
    in_isr = 1;
    if (en[0] && (R16_PA_INT_EN & PIN_NFC_FD) && due(R32_PA_OUT, R32_PA_PIN, PIN_NFC_FD)) { GPIOA_IRQHandler(); r = 1; }
    if (en[1] && (((R16_PB_INT_EN & PIN_ACC_INT) && due(R32_PB_OUT, R32_PB_PIN, PIN_ACC_INT)) || ((R16_PB_INT_EN & PIN_VBUS_DET) && due(R32_PB_OUT, R32_PB_PIN, PIN_VBUS_DET)) || ((R16_PB_INT_EN & (PIN_KEY >> 14)) && due(R32_PB_OUT, R32_PB_PIN, PIN_KEY)))) { GPIOB_IRQHandler(); r = 1; }
    in_isr = 0; return r;
}
static void event(void)
{
    if (what == 0) R32_PB_PIN |= PIN_ACC_INT; else if (what == 1) R32_PB_PIN &= ~PIN_KEY; else if (what == 2) R32_PB_PIN |= PIN_VBUS_DET; else if (what == 3) R32_PA_PIN &= ~PIN_NFC_FD;
}
static void tick32(void) { static int k; if ((lse_ok || lsi_on) && !(++k & 31)) cnt32 = (cnt32 + 1) % RTC_MAX_COUNT; }
static void step(void) { st.CNT += 60; tick32(); if (n++ == hit) event(); if (!in_isr) isr(); }
static void DelayUs_(uint32_t t) { st.CNT += 60 * t; }
void DelayUs(uint32_t t) { DelayUs_(t); }
uint32_t RTC_GetCycle32k(void) { return cnt32; }
static void LowPower_Sleep(int m)                         /* 事件可以落在这里面、WFI 之前 */
{
    uint32_t c = 0;
    int i;
    for (i = 0; i < 20; i++) step();
    while (!isr()) {
        if (!(lse_ok || lsi_on)) { CHECK(0, "没有 32K 时钟就睡下去了"); return; }
        cnt32 = (cnt32 + 1) % RTC_MAX_COUNT; c++;
        if (en[2] && (R8_RTC_MODE_CTRL & RB_RTC_TRIG_EN) && cnt32 == R32_RTC_TRIG) { RTC_IRQHandler(); break; }
        if (c > 70 * 32768u) { CHECK(0, "睡了 70 s 还没醒"); break; }
    }
    slept_ms = c * 1000 / 32768;
}
static void reset(void) { memset(en, 0, 3); R32_PA_PIN = PIN_NFC_FD; R32_PB_PIN = PIN_KEY; oa = ob = ca = cb = 0; R16_PA_INT_EN = R16_PB_INT_EN = 0; n = 0; slept_ms = 0; }
int main(void)
{
    static const char *const W[] = {"动作", "按键", "插 USB", "手机"};
    int total = 0, done = 0, late = 0, worst = 0;
    R8_CK32K_CONFIG = RB_CLK_OSC32K_XT;
    hit = -1; what = -1; reset(); board_sleep(1, 0, 0); total = n;
    CHECK(slept_ms > 59000 && slept_ms <= 60001, "没有信号时应睡 60 s，实际 %d ms", slept_ms); CHECK(!(R8_RTC_MODE_CTRL & RB_RTC_TRIG_EN), "醒来后闹钟没关");
    for (what = 0; what < 4; what++)
        for (hit = 0; hit < total; hit++) { reset(); board_sleep(1, 0, 0); if (n <= hit) break; /* 这一轮信号没来得及发出 */ done++; if (slept_ms > worst) worst = slept_ms; if (slept_ms > 3) late++; CHECK(slept_ms <= 3, "%s 在第 %d/%d 步到来，过了 %d ms 才醒", W[what], hit, total, slept_ms); }
    CHECK(done > 4 * (total - 100), "只测到 %d 个时刻", done);
    cnt32 = RTC_MAX_COUNT - 100; hit = -1; what = -1; reset(); board_sleep(1, 0, 0); CHECK(slept_ms > 59000 && slept_ms <= 60001, "跨过一天时睡了 %d ms", slept_ms);
    lse_ok = 0; reset(); board_sleep(1, 0, 0); CHECK(lsi_on && slept_ms > 59000, "晶振不起振时没换内部时钟"); CHECK(!x32k_used() && !x32k_ok() && lsi_on, "自检应报告晶振没起振，并退回内部时钟");
    lse_ok = 1; CHECK(x32k_ok() && x32k_used(), "晶振恢复后没有换回来");
    printf("睡眠定时器：4 种信号共 %d 个时刻，最慢 %d ms 醒来，超时 %d，%s\n", done, worst, late, fails ? "没有通过" : "通过"); return fails != 0;
}
