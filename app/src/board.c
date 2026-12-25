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
        if (!charging()) return 100;                            /* 充电芯片已停充 */
        mv -= 60;                                               /* 充电时端电压偏高 */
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
__INTERRUPT __HIGH_CODE void GPIOA_IRQHandler(void) { aim(); woke = 1; }
__INTERRUPT __HIGH_CODE void GPIOB_IRQHandler(void) { aim(); woke = 1; }
__INTERRUPT __HIGH_CODE void RTC_IRQHandler(void)
{
    R8_RTC_FLAG_CTRL = RB_RTC_TMR_CLR | RB_RTC_TRIG_CLR;
    woke = 1;
}

void board_sleep(int acc)
{
    uint32_t t;

    GPIOA_ModeCfg(PIN_SCL | PIN_SDA, GPIO_ModeIN_Floating);
    GPIOA_ResetBits(PIN_I2C_VCC);
    woke = 0;
    R16_PA_INT_MODE &= ~PIN_NFC_FD;
    R16_PB_INT_MODE &= ~PB_BITS;
    aim();
    R16_PA_INT_EN |= PIN_NFC_FD;
    R16_PB_INT_EN |= PB_BITS & ~(acc ? 0 : PIN_ACC_INT);
    PWR_PeriphWakeUpCfg(ENABLE, RB_SLP_GPIO_WAKE | RB_SLP_RTC_WAKE, Long_Delay);
    PFIC_EnableIRQ(GPIO_A_IRQn);
    PFIC_EnableIRQ(GPIO_B_IRQn);

    /* 兜底：每分钟醒一次重看引脚。中断恰好落在入睡前一刻时，不至于一直睡下去 */
    t = RTC_GetCycle32k() + 60 * 32768u;
    if (t >= RTC_MAX_COUNT) t -= RTC_MAX_COUNT;
    sys_safe_access_enable();
    R32_RTC_TRIG = t;
    R8_RTC_MODE_CTRL |= RB_RTC_TRIG_EN;
    sys_safe_access_disable();
    R8_RTC_FLAG_CTRL = RB_RTC_TMR_CLR | RB_RTC_TRIG_CLR;
    PFIC_EnableIRQ(RTC_IRQn);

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
