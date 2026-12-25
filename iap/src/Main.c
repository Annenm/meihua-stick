/*
 * 梅花签 USB IAP 引导程序（基于 WCH CH592 EVT USB_IAP 例程修改）
 *
 * 位置：Flash 0x00000000–0x00000FFF（4 KB），APP 从 0x00001000 开始。
 *
 * 进入 IAP 的条件（满足任一）：
 *   1. APP 在 R8_GLOB_RESET_KEEP 写入 0x1A 后软件复位（按住按键插 USB，或网页命令）
 *   2. 看门狗等复位时按住按键（PB22，按下接地），APP 出错时用
 *   3. APP 区为空（0x1000 处为 0xFFFFFFFF），例如第一次只烧了 IAP
 * PB7 是点阵驱动 IS31FL3729 的使能脚：APP 复位前画好的箭头留在驱动里，这里以 4 Hz 闪烁；用 WCHMcuIAP 上位机通过 USB 下载 APP。
 * 60 s 内 USB 无数据且 APP 有效 → 自动跳转 APP。
 * 不接电池第一次烧录：按住按键插 USB，进的是芯片自带的下载模式（WCHISPStudio）。
 */

#include "CH59x_common.h"
#include "iap.h"

#define KEY_PIN     GPIO_Pin_22     /* PB22，按下为低 */
#define KEEP_RUNNING    0xA5        /* 与 app/src/board.h 一致 */
#define KEEP_ENTER_IAP  0x1A
#define LED_PIN     GPIO_Pin_7      /* PB7，LED_SDB，高电平亮 */

#define APP_IS_BLANK()  (*(volatile uint32_t *)APP_CODE_START_ADDR == 0xFFFFFFFFUL)

/*********************************************************************
 * 精简延时（60 MHz）。不链接 SDK 的 CH59x_sys.c：它的 .highcode 函数
 * 无法被 --gc-sections 去掉，会多占约 700 字节，使 IAP 超出 4 KB。
 */
__HIGH_CODE
void mDelayuS(uint16_t t)
{
    uint32_t i = (uint32_t)t * 15;
    do
    {
        __nop();
    } while (--i);
}

__HIGH_CODE
void mDelaymS(uint16_t t)
{
    while (t--)
        mDelayuS(1000);
}

/*********************************************************************
 * 时钟：60 MHz PLL（与原例程相同，精简实现以控制体积）
 */
__HIGH_CODE
void mySetSysClock()
{
    sys_safe_access_enable();
    R8_PLL_CONFIG &= ~(1 << 5);
    sys_safe_access_disable();

    sys_safe_access_enable();
    R32_CLK_SYS_CFG = (1 << 6) | (CLK_SOURCE_PLL_60MHz & 0x1f) | RB_TX_32M_PWR_EN | RB_PLL_PWR_EN;
    __nop();
    __nop();
    __nop();
    __nop();
    sys_safe_access_disable();

    sys_safe_access_enable();
    R8_FLASH_CFG = 0X52;
    sys_safe_access_disable();

    sys_safe_access_enable();
    R8_PLL_CONFIG |= 1 << 7;
    sys_safe_access_disable();
}

/*********************************************************************
 * IAP 主循环（放在 RAM 中运行）
 */
__attribute__((section(".highcode")))
void Main_Circulation()
{
    uint16_t j = 0;
    uint16_t blink = 0;

    while (1)
    {
        j++;
        if (j > 5)  /* 约 100 us 处理一次 USB */
        {
            j = 0;
            USB_DevTransProcess();
        }
        DelayUs(20);

        /* LED：每 125 ms 翻转一次 → 4 Hz 闪烁 */
        if (++blink >= 6250)
        {
            blink = 0;
            if (R32_PB_OUT & LED_PIN)
                R32_PB_CLR = LED_PIN;
            else
                R32_PB_OUT |= LED_PIN;
        }

        g_tcnt++;
        /* 约 60 s 无 USB 数据 → 回到 APP。实时检查首字：擦除后/升级未完成时 APP 为空，留在 IAP */
        if (g_tcnt > 3000000 && !APP_IS_BLANK())
        {
            R8_USB_CTRL = RB_UC_RESET_SIE;
            R16_PIN_ANALOG_IE &= ~(RB_PIN_USB_DP_PU | RB_PIN_USB_IE);
            R32_PB_CLR = LED_PIN;
            DelayMs(10);
            jumpApp();
        }
    }
}

/*********************************************************************
 * 上电时按键是否按住：连续 20 ms 每 1 ms 采样都为低才算按住
 */
static uint8_t key_held_at_boot(void)
{
    uint8_t i;

    R32_PB_PD_DRV &= ~KEY_PIN;
    R32_PB_PU |= KEY_PIN;
    R32_PB_DIR &= ~KEY_PIN;
    DelayMs(5);

    for (i = 0; i < 20; i++)
    {
        if (GPIOB_ReadPortPin(KEY_PIN))
            return 0;
        DelayMs(1);
    }
    return 1;
}

int main(void)
{
    mySetSysClock();

    if (R8_GLOB_RESET_KEEP == KEEP_ENTER_IAP)
        R8_GLOB_RESET_KEEP = KEEP_RUNNING;  /* 只生效一次；0 表示断过电，留给 APP 判断 */
    else if (!key_held_at_boot() && !APP_IS_BLANK())
    {
        jumpApp();
    }

    /* LED 推挽输出，先点亮 */
    R32_PB_PD_DRV &= ~LED_PIN;
    R32_PB_OUT |= LED_PIN;
    R32_PB_DIR |= LED_PIN;

    /* USB 初始化（查询方式，与原例程相同） */
    R8_USB_CTRL = 0x00;

    R8_UEP4_1_MOD = RB_UEP4_RX_EN | RB_UEP4_TX_EN | RB_UEP1_RX_EN | RB_UEP1_TX_EN;
    R8_UEP2_3_MOD = RB_UEP2_RX_EN | RB_UEP2_TX_EN | RB_UEP3_RX_EN | RB_UEP3_TX_EN;

    R16_UEP0_DMA = (uint16_t)(uint32_t)EP0_Databuf;
    R16_UEP1_DMA = (uint16_t)(uint32_t)EP1_Databuf;
    R16_UEP2_DMA = (uint16_t)(uint32_t)EP2_Databuf;
    R16_UEP3_DMA = (uint16_t)(uint32_t)EP3_Databuf;

    R8_UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
    R8_UEP1_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK | RB_UEP_AUTO_TOG;
    R8_UEP2_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK | RB_UEP_AUTO_TOG;
    R8_UEP3_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK | RB_UEP_AUTO_TOG;
    R8_UEP4_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;

    R8_USB_DEV_AD = 0x00;
    R8_USB_CTRL = RB_UC_DEV_PU_EN | RB_UC_INT_BUSY | RB_UC_DMA_EN;
    R16_PIN_ANALOG_IE |= RB_PIN_USB_IE | RB_PIN_USB_DP_PU;
    R8_USB_INT_FG = 0xFF;
    R8_UDEV_CTRL = RB_UD_PD_DIS | RB_UD_PORT_EN;
    R8_USB_INT_EN = 0;

    Main_Circulation();
}
