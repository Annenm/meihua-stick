/* 梅花签引脚（CH592F，PCB 冻结版） */
#ifndef BOARD_H
#define BOARD_H
#include "CH59x_common.h"
#include "params.h"
/* PA */
#define PIN_CHRG        GPIO_Pin_8      /* BQ21040 充电中 = 低，开漏 */
#define PIN_BAT_ADC     GPIO_Pin_9      /* AIN13，电池 1/2 分压 */
#define PIN_SCL         GPIO_Pin_12
#define PIN_NFC_FD      GPIO_Pin_13     /* 手机靠近 = 低，开漏 */
#define PIN_SDA         GPIO_Pin_14
#define PIN_I2C_VCC     GPIO_Pin_15     /* NFC 标签和 I2C 上拉的电源 */
#define PIN_X32K        (GPIO_Pin_10 | GPIO_Pin_11)
/* PB */
#define PIN_ACC_INT     GPIO_Pin_4      /* LIS2DW12 INT1，高有效 */
#define PIN_LED_SDB     GPIO_Pin_7      /* IS31FL3729 使能 */
#define PIN_USB         (GPIO_Pin_10 | GPIO_Pin_11)
#define PIN_VBUS_DET    GPIO_Pin_13     /* VBUS 1/2 分压 */
#define PIN_KEY         GPIO_Pin_22     /* 按下 = 低，外部上拉 */

/* R8_GLOB_RESET_KEEP 只有真正断电才清零：用来判断断过电，也用来通知 IAP */
#define KEEP_RUNNING    0xA5
#define KEEP_ENTER_IAP  0x1A

void     board_init(void);              /* 时钟、引脚、计时器 */
uint32_t millis(void);
#define  ticks()        ((uint32_t)SysTick->CNT)    /* 60 MHz */
void     wdt_feed(void);
void     delay_ms(uint32_t ms);         /* 期间喂狗 */
static inline int key_down(void)   { return !(R32_PB_PIN & PIN_KEY); }
static inline int vbus_on(void)    { return !!(R32_PB_PIN & PIN_VBUS_DET); }
static inline int nfc_field(void)  { return !(R32_PA_PIN & PIN_NFC_FD); }
static inline int acc_int(void)    { return !!(R32_PB_PIN & PIN_ACC_INT); }
int      charging(void);
void     chrg_pull(int vbus);           /* 只在插 USB 时上拉 CHRG */
uint16_t bat_mv(void);
uint8_t  bat_pct(uint16_t mv, int vbus);
/* 睡到有引脚变化为止；acc = 是否允许加速度计唤醒；v、f = 调用者已经知道的 USB 和手机状态，和现在不符就不睡 */
void     board_sleep(int acc, int v, int f);
int      x32k_used(void);               /* 现在用的是晶振（0 = 已退回内部 32K，时间不可信） */
int      x32k_ok(void);                 /* 晶振在走；已退回内部时钟时会再试一次，最多约 1.5 s */
void     enter_iap(void);
#endif
