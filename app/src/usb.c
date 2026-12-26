#include "board.h"
#include "usb.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#undef pSetupReqPak

static const uint8_t DEV[] = {18, 1, 0x00, 0x02, 0x02, 0x02, 0, 64,     /* 子类也要是 02，Windows 自带的串口驱动才认 */
    0x09, 0x12, 0x01, 0x00,                 /* 1209:0001 = pid.codes 的测试用编号，仅限样机 */
    0x00, 0x01, 1, 2, 0, 1};
static const uint8_t CFG[] = {
    9, 2, 67, 0, 2, 1, 0, 0x80, 100,
    9, 4, 0, 0, 1, 0x02, 0x02, 0x01, 0,                 /* 通信接口 */
    5, 0x24, 0x00, 0x10, 0x01,
    5, 0x24, 0x01, 0x00, 1,
    4, 0x24, 0x02, 0x02,
    5, 0x24, 0x06, 0, 1,
    7, 5, 0x81, 3, 8, 0, 64,
    9, 4, 1, 0, 2, 0x0A, 0, 0, 0,                       /* 数据接口 */
    7, 5, 0x02, 2, 64, 0, 0,
    7, 5, 0x82, 2, 64, 0, 0};
static const uint8_t LANG[] = {4, 3, 0x09, 0x04};
static const char *const STR[] = {"PCB Fortune Stick", "MEIHUA STICK"};

__attribute__((aligned(4))) static uint8_t ep0[64 * 3], ep1[128], ep2[128];
static uint8_t line_coding[7] = {0x00, 0xC2, 0x01, 0x00, 0, 0, 8};
static uint8_t powered, configured, addr, req, reqtype, tx_busy, tx_zlp;
static uint16_t left;
static const uint8_t *src;
static uint8_t strbuf[2 + 2 * 24];
static char rx[256], tx[768];
static uint16_t rx_n, tx_h, tx_t;
static uint8_t rx_ready, rx_over;

static void bus_reset(void)
{
    R8_USB_DEV_AD = 0;
    R8_UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
    R8_UEP1_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK | RB_UEP_AUTO_TOG;
    R8_UEP2_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK | RB_UEP_AUTO_TOG;
    configured = tx_busy = tx_zlp = addr = 0;
    rx_n = rx_ready = rx_over = tx_h = tx_t = 0;
}

void usb_on(void)
{
    if (powered) return;
    GPIOB_ModeCfg(PIN_USB, GPIO_ModeIN_Floating);
    R8_USB_CTRL = 0;
    R8_UEP4_1_MOD = RB_UEP1_RX_EN | RB_UEP1_TX_EN;
    R8_UEP2_3_MOD = RB_UEP2_RX_EN | RB_UEP2_TX_EN;
    R16_UEP0_DMA = (uint16_t)(uint32_t)ep0;
    R16_UEP1_DMA = (uint16_t)(uint32_t)ep1;
    R16_UEP2_DMA = (uint16_t)(uint32_t)ep2;
    bus_reset();
    R8_USB_CTRL = RB_UC_DEV_PU_EN | RB_UC_INT_BUSY | RB_UC_DMA_EN;
    R16_PIN_ANALOG_IE |= RB_PIN_USB_IE | RB_PIN_USB_DP_PU;
    R8_USB_INT_FG = 0xFF;
    R8_UDEV_CTRL = RB_UD_PD_DIS | RB_UD_PORT_EN;
    R8_USB_INT_EN = 0;
    powered = 1;
}

void usb_off(void)
{
    if (!powered) return;
    R8_UDEV_CTRL = 0;
    R8_USB_CTRL = RB_UC_RESET_SIE | RB_UC_CLR_ALL;
    R16_PIN_ANALOG_IE &= ~(RB_PIN_USB_DP_PU | RB_PIN_USB_IE);
    GPIOB_ModeCfg(PIN_USB, GPIO_ModeIN_PD);
    powered = configured = 0;
}

static int send0(void)                      /* 装入控制端点的下一包 */
{
    int n = left > 64 ? 64 : left;
    memcpy(ep0, src, n);
    src += n;
    left -= n;
    return n;
}

static void setup(void)
{
    uint8_t type = ep0[0], len = 0, ok = 1;
    uint16_t val = ep0[2] | ep0[3] << 8, idx = ep0[4], want = ep0[6] | ep0[7] << 8;
    static uint8_t two[2];
    int i;

    req = ep0[1];
    reqtype = type;
    left = 0;
    if ((type & 0x60) == 0x20) {            /* CDC 类请求 */
        if (req == 0x21) { src = line_coding; left = 7; }                       /* GET_LINE_CODING */
        else if (req != 0x20 && req != 0x22) ok = 0;                            /* SET_LINE_CODING / 控制线 */
    } else if (type & 0x60) ok = 0;
    else switch (req) {
    case USB_GET_DESCRIPTOR:
        if (val >> 8 == 1)      { src = DEV; left = sizeof DEV; }
        else if (val >> 8 == 2) { src = CFG; left = sizeof CFG; }
        else if (val == 0x300)  { src = LANG; left = 4; }
        else if (val >> 8 == 3 && (val & 0xFF) <= 2) {
            const char *s = STR[(val & 0xFF) - 1];
            for (i = 0; s[i]; i++) { strbuf[2 + 2 * i] = s[i]; strbuf[3 + 2 * i] = 0; }
            strbuf[0] = 2 + 2 * i; strbuf[1] = 3;
            src = strbuf; left = strbuf[0];
        } else ok = 0;
        break;
    case USB_SET_ADDRESS: addr = val & 0x7F; break;
    case USB_SET_CONFIGURATION: configured = val & 0xFF; break;
    case USB_GET_CONFIGURATION: two[0] = configured; src = two; left = 1; break;
    case USB_GET_INTERFACE: two[0] = 0; src = two; left = 1; break;
    case USB_SET_INTERFACE: break;
    case USB_GET_STATUS: two[0] = two[1] = 0; src = two; left = 2; break;
    case USB_CLEAR_FEATURE:
        if ((type & 0x1F) == 2) {
            if (idx == 0x82) { R8_UEP2_CTRL = (R8_UEP2_CTRL & ~(RB_UEP_T_TOG | MASK_UEP_T_RES)) | UEP_T_RES_NAK; tx_busy = 0; }
            else if (idx == 0x02) R8_UEP2_CTRL = (R8_UEP2_CTRL & ~(RB_UEP_R_TOG | MASK_UEP_R_RES)) | UEP_R_RES_ACK;
            else if (idx == 0x81) R8_UEP1_CTRL = (R8_UEP1_CTRL & ~(RB_UEP_T_TOG | MASK_UEP_T_RES)) | UEP_T_RES_NAK;
        }
        break;
    default: ok = 0;
    }
    if (!ok) {
        R8_UEP0_CTRL = RB_UEP_R_TOG | RB_UEP_T_TOG | UEP_R_RES_STALL | UEP_T_RES_STALL;
        return;
    }
    if (left > want) left = want;
    if (type & 0x80) len = send0();
    R8_UEP0_T_LEN = len;
    R8_UEP0_CTRL = RB_UEP_R_TOG | RB_UEP_T_TOG | UEP_R_RES_ACK | UEP_T_RES_ACK;
}

static void rx_bytes(const uint8_t *p, int n)
{
    while (n--) {
        char c = *p++;
        if (c == '\r' || c == '\n') {
            if (rx_n && !rx_over) { rx[rx_n] = 0; rx_ready = 1; }
            if (rx_over) usb_print("ERR 太长\n");
            rx_over = 0;
            if (rx_ready) return;           /* 一次只处理一行；协议是一问一答 */
            rx_n = 0;
        } else if (rx_n < sizeof rx - 1) rx[rx_n++] = c;
        else rx_over = 1;
    }
}

static void tx_kick(void)
{
    int n = 0;
    if (!configured || tx_busy) return;
    while (n < 64 && tx_t != tx_h) { ep2[64 + n++] = tx[tx_t]; tx_t = (tx_t + 1) % sizeof tx; }
    if (!n && !tx_zlp) return;
    tx_zlp = n == 64;                       /* 正好整包时补一个空包，电脑才会立刻收下 */
    tx_busy = 1;
    R8_UEP2_T_LEN = n;
    R8_UEP2_CTRL = (R8_UEP2_CTRL & ~MASK_UEP_T_RES) | UEP_T_RES_ACK;
}

void usb_poll(void)
{
    uint8_t f;
    if (!powered) return;
    f = R8_USB_INT_FG;
    if (f & RB_UIF_TRANSFER) {
        uint8_t st = R8_USB_INT_ST;
        if ((st & MASK_UIS_TOKEN) != MASK_UIS_TOKEN) {              /* 11 = 空闲，只是 SETUP */
            switch (st & (MASK_UIS_TOKEN | MASK_UIS_ENDP)) {
            case UIS_TOKEN_IN:
                if (req == USB_SET_ADDRESS && !(reqtype & 0x60)) {
                    R8_USB_DEV_AD = (R8_USB_DEV_AD & RB_UDA_GP_BIT) | addr;
                    R8_UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
                } else if (reqtype & 0x80) {
                    R8_UEP0_T_LEN = send0();
                    R8_UEP0_CTRL = (R8_UEP0_CTRL ^ RB_UEP_T_TOG);
                } else {
                    R8_UEP0_T_LEN = 0;
                    R8_UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
                }
                break;
            case UIS_TOKEN_OUT:
                if (req == 0x20 && (reqtype & 0x60) == 0x20 && R8_USB_RX_LEN == 7) {
                    memcpy(line_coding, ep0, 7);
                    R8_UEP0_T_LEN = 0;
                    R8_UEP0_CTRL = RB_UEP_T_TOG | UEP_R_RES_ACK | UEP_T_RES_ACK;    /* 状态阶段 */
                } else R8_UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
                break;
            case UIS_TOKEN_IN | 1:
                R8_UEP1_CTRL = (R8_UEP1_CTRL & ~MASK_UEP_T_RES) | UEP_T_RES_NAK;
                break;
            case UIS_TOKEN_IN | 2:
                R8_UEP2_CTRL = (R8_UEP2_CTRL & ~MASK_UEP_T_RES) | UEP_T_RES_NAK;
                tx_busy = 0;
                break;
            case UIS_TOKEN_OUT | 2:
                if (st & RB_UIS_TOG_OK) rx_bytes(ep2, R8_USB_RX_LEN);
                if (rx_ready)               /* 主程序取走之前先不收 */
                    R8_UEP2_CTRL = (R8_UEP2_CTRL & ~MASK_UEP_R_RES) | UEP_R_RES_NAK;
                break;
            }
            R8_USB_INT_FG = RB_UIF_TRANSFER;                        /* 两者同时来时，手册要求普通事务和 SETUP 各清一次 */
        }
        if (R8_USB_INT_ST & RB_UIS_SETUP_ACT) setup();
        R8_USB_INT_FG = RB_UIF_TRANSFER;
    } else if (f & RB_UIF_BUS_RST) {
        bus_reset();
        R8_USB_INT_FG = RB_UIF_BUS_RST;
    } else if (f) R8_USB_INT_FG = f;
    tx_kick();
}

/* 电脑认过就一直算在用，电脑休眠时也不关：关了 USB，电脑醒来就找不到签，要重插才行。这时由 USB 供电，不耗电池 */
int usb_active(void) { return powered && configured; }

char *usb_line(void)
{
    if (!rx_ready) return NULL;
    rx_ready = rx_n = 0;
    R8_UEP2_CTRL = (R8_UEP2_CTRL & ~MASK_UEP_R_RES) | UEP_R_RES_ACK;
    return rx;
}

void usb_print(const char *fmt, ...)
{
    static char b[512];
    va_list a;
    char *p = b;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    for (; *p; p++) {
        uint16_t h = (tx_h + 1) % sizeof tx;
        if (h == tx_t) break;               /* 电脑没在收：丢掉 */
        tx[tx_h] = *p;
        tx_h = h;
    }
}
