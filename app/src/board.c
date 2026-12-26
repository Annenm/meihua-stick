#include "board.h"

void wdt_feed(void) { WWDG_SetCounter(0); }

uint32_t millis(void)
{
    static uint32_t last, acc, ms;
    uint32_t n = ticks();
    acc += n - last;
    last = n;
    if (acc >= 60000) { ms += acc / 60000; acc %= 60000; }
    return ms;
}

void delay_ms(uint32_t t)
{
    uint32_t s = millis();
    while (millis() - s < t) wdt_feed();
}

void board_init(void)
{
    HSECFG_Capacitance(HSE_CAP);
    SetSysClock(CLK_SOURCE_PLL_60MHz);
    SysTick->CTLR = SysTick_CTLR_STCLK | SysTick_CTLR_STE;      /* 自由运行，不开中断 */

    GPIOA_ModeCfg(GPIO_Pin_All & ~(PIN_X32K | PIN_BAT_ADC | PIN_NFC_FD | PIN_SCL | PIN_SDA | PIN_I2C_VCC), GPIO_ModeIN_PD);
    GPIOA_ModeCfg(PIN_BAT_ADC | PIN_SCL | PIN_SDA, GPIO_ModeIN_Floating);
    GPIOA_ModeCfg(PIN_NFC_FD, GPIO_ModeIN_PU);
    GPIOA_ResetBits(PIN_I2C_VCC | PIN_SCL | PIN_SDA);
    GPIOA_ModeCfg(PIN_I2C_VCC, GPIO_ModeOut_PP_5mA);
    R32_PIN_CONFIG2 |= PIN_BAT_ADC;                             /* 半电压脚关掉数字输入，防漏电 */

    GPIOB_ModeCfg(GPIO_Pin_All & ~(PIN_ACC_INT | PIN_LED_SDB | PIN_VBUS_DET | PIN_KEY | GPIO_Pin_14 | GPIO_Pin_15 | GPIO_Pin_23), GPIO_ModeIN_PD);
    GPIOB_ModeCfg(GPIO_Pin_23, GPIO_ModeIN_PU);
    GPIOB_ModeCfg(PIN_ACC_INT | PIN_VBUS_DET | PIN_KEY, GPIO_ModeIN_Floating);
    GPIOB_ResetBits(PIN_LED_SDB);
    GPIOB_ModeCfg(PIN_LED_SDB, GPIO_ModeOut_PP_5mA);

    wdt_feed();
    WWDG_ResetCfg(ENABLE);                                      /* 约 0.56 s；睡眠时主时钟停，不计数 */

    if (!(R8_CK32K_CONFIG & RB_CLK_OSC32K_XT)) {                /* 复位后不重复动 32K，RTC 继续走 */
        LSECFG_Capacitance(LSE_CAP);
        LSECFG_Current(LSE_RCur_200);                           /* 起振用大电流，走稳后在 board_sleep 里调回 */
        LClk32K_Cfg(Clk32K_LSE, ENABLE);
        LClk32K_Select(Clk32K_LSE);
    }
}

void chrg_pull(int vbus) { GPIOA_ModeCfg(PIN_CHRG, vbus ? GPIO_ModeIN_PU : GPIO_ModeIN_PD); }
int  charging(void)      { return vbus_on() && !(R32_PA_PIN & PIN_CHRG); }

uint16_t bat_mv(void)
{
    static int16_t cal;
    static uint8_t done;
    int32_t s = 0;
    int i;

    ADC_ExtSingleChSampInit(SampleFreq_3_2, ADC_PGA_1_2);       /* Vi = (ADC/1024 − 1) × 1.05 V */
    ADC_ChannelCfg(13);
    if (!done) { cal = ADC_DataCalib_Rough(); done = 1; }
    for (i = 0; i < 4; i++) ADC_ExcutSingleConver();
    for (i = 0; i < 16; i++) s += (int16_t)ADC_ExcutSingleConver() + cal;
    R8_ADC_CFG &= ~RB_ADC_POWER_ON;
    s = (s - 16 * 1024) * 1050 / (16 * 1024) * 2;               /* 分压 1:1 */
    s = s * (1000 + BAT_CAL) / 1000;
    return s < 0 ? 0 : s;
}

uint8_t bat_pct(uint16_t mv, int vbus)
{
    static const uint16_t v[] = {3350, 3600, 3680, 3730, 3780, 3840, 3920, 4000, 4080, 4160};
    static const uint8_t  p[] = {0,    8,    18,   30,   42,   55,   68,   80,   91,   100};
    int i;
    if (vbus) {
        if (!charging()) { if (mv >= 4100) return 100; }        /* 充满停充；没接电池、保护时也不充，不能都算满 */
        else mv = mv > 60 ? mv - 60 : 0;                        /* 充电时端电压偏高 */
    }
    if (mv <= v[0]) return 0;
    for (i = 1; i < 10; i++)
        if (mv < v[i]) {
            uint8_t r = p[i - 1] + (mv - v[i - 1]) * (p[i] - p[i - 1]) / (v[i] - v[i - 1]);
            return vbus && r > 95 ? 95 : r;
        }
    return vbus ? 95 : 100;
}

/* ---- 睡眠：四个引脚用电平唤醒，中断里把极性翻到相反电平，不会反复触发 ---- */
#define PB_BITS         (PIN_ACC_INT | PIN_VBUS_DET | (PIN_KEY >> 14))  /* PB22 的中断位在 bit8 */
static volatile uint8_t woke;

__HIGH_CODE static void aim(void)
{
    uint32_t a = R32_PA_PIN, b = R32_PB_PIN;
    /* OUT = 1 高电平触发，0 低电平触发 */
    if (a & PIN_NFC_FD) R32_PA_CLR = PIN_NFC_FD; else R32_PA_OUT |= PIN_NFC_FD;
    if (b & PIN_ACC_INT) R32_PB_CLR = PIN_ACC_INT; else R32_PB_OUT |= PIN_ACC_INT;
    if (b & PIN_VBUS_DET) R32_PB_CLR = PIN_VBUS_DET; else R32_PB_OUT |= PIN_VBUS_DET;
    if (b & PIN_KEY) R32_PB_CLR = PIN_KEY; else R32_PB_OUT |= PIN_KEY;
    R16_PA_INT_IF = PIN_NFC_FD;
    R16_PB_INT_IF = PB_BITS;
}
/* 中断若恰好落在“查完 woke”和真正入睡之间，芯片照样会睡下去，而信号已经用掉了。
 * 所以每次引脚中断都把 RTC 闹钟改到 2 ms 后：万一睡着了，马上会再醒来看引脚 */
__HIGH_CODE static void alarm(uint32_t cyc)
{
    uint32_t t;
    do t = R32_RTC_CNT_32K; while (t != R32_RTC_CNT_32K);
    t += cyc;
    if (t >= RTC_MAX_COUNT) t -= RTC_MAX_COUNT;
    sys_safe_access_enable();
    R32_RTC_TRIG = t;
    R8_RTC_MODE_CTRL |= RB_RTC_TRIG_EN;
    sys_safe_access_disable();
}
__INTERRUPT __HIGH_CODE void GPIOA_IRQHandler(void) { aim(); woke = 1; alarm(64); }
__INTERRUPT __HIGH_CODE void GPIOB_IRQHandler(void) { aim(); woke = 1; alarm(64); }
__INTERRUPT __HIGH_CODE void RTC_IRQHandler(void)
{
    R8_RTC_FLAG_CTRL = RB_RTC_TMR_CLR | RB_RTC_TRIG_CLR;
    woke = 1;
}

static uint8_t lse_calm;                /* 晶振已走稳：调回额定电流，内部 32K 已关 */
static int x32k_runs(void)
{
    uint32_t c = RTC_GetCycle32k();
    delay_ms(2);
    return RTC_GetCycle32k() != c;
}
int x32k_used(void) { return !!(R8_CK32K_CONFIG & RB_CLK_OSC32K_XT); }
int x32k_ok(void)
{
    int i;
    if (x32k_used()) return x32k_runs();
    LSECFG_Current(LSE_RCur_200);
    LClk32K_Select(Clk32K_LSE);                                 /* 之前退回了内部时钟：再给晶振 1.5 s */
    for (i = 0; i < 750; i++) if (x32k_runs()) return 1;
    LClk32K_Select(Clk32K_LSI);
    return 0;
}

void board_sleep(int acc, int v, int f)
{
    /* 睡眠闹钟靠 32K 时钟。晶振没起振就改用内部 32K：走时不准，但不会一睡不醒；校时或自检时再试晶振 */
    if (x32k_used()) {
        if (x32k_runs()) {
            if (!lse_calm) { LSECFG_Current(LSE_RCur_100); LClk32K_Cfg(Clk32K_LSI, DISABLE); lse_calm = 1; }
        } else {
            LClk32K_Cfg(Clk32K_LSI, ENABLE);
            delay_ms(2);
            LClk32K_Select(Clk32K_LSI);
            lse_calm = 0;
        }
    }
    GPIOA_ModeCfg(PIN_SCL | PIN_SDA, GPIO_ModeIN_Floating);
    GPIOA_ResetBits(PIN_I2C_VCC);
    woke = 0;
    /* 兜底：每分钟醒一次重看引脚。必须在开引脚中断之前设，否则会盖掉中断里设的 2 ms 闹钟 */
    alarm(60 * 32768u);
    R8_RTC_FLAG_CTRL = RB_RTC_TMR_CLR | RB_RTC_TRIG_CLR;
    PFIC_ClearPendingIRQ(RTC_IRQn);
    PFIC_EnableIRQ(RTC_IRQn);
    R16_PA_INT_MODE &= ~PIN_NFC_FD;
    R16_PB_INT_MODE &= ~PB_BITS;
    aim();
    R16_PA_INT_EN |= PIN_NFC_FD;
    R16_PB_INT_EN |= PB_BITS & ~(acc ? 0 : PIN_ACC_INT);
    PWR_PeriphWakeUpCfg(ENABLE, RB_SLP_GPIO_WAKE | RB_SLP_RTC_WAKE, Long_Delay);
    PFIC_EnableIRQ(GPIO_A_IRQn);
    PFIC_EnableIRQ(GPIO_B_IRQn);

    /* 布置好以后再核对一遍：在这之前刚到的信号，aim() 会把它当成“现状”，等不到下一次变化 */
    if (key_down() || vbus_on() != v || nfc_field() != f || (acc && acc_int())) woke = 1;
    wdt_feed();
    if (!woke) {
        LowPower_Sleep(RB_PWR_RAM2K | RB_PWR_RAM24K | RB_PWR_EXTEND | RB_XT_PRE_EN);
        HSECFG_Current(HSE_RCur_100);
        DelayUs(200);
    }
    wdt_feed();

    PFIC_DisableIRQ(GPIO_A_IRQn);
    PFIC_DisableIRQ(GPIO_B_IRQn);
    PFIC_DisableIRQ(RTC_IRQn);
    sys_safe_access_enable();
    R8_RTC_MODE_CTRL &= ~RB_RTC_TRIG_EN;        /* 醒着时不用闹钟，校时函数也要借用这个寄存器 */
    sys_safe_access_disable();
    R16_PA_INT_EN &= ~PIN_NFC_FD;
    R16_PB_INT_EN &= ~PB_BITS;
}

void enter_iap(void)
{
    uint32_t t = millis();
    /* 等按键松开再复位：PB22 为低时复位会进芯片自带的下载模式 */
    while (key_down() && millis() - t < 30000) wdt_feed();
    delay_ms(20);
    R8_GLOB_RESET_KEEP = KEEP_ENTER_IAP;
    SYS_ResetExecute();
    while (1);
}
