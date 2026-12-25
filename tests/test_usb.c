/* 模拟电脑枚举并收发数据，检查 usb.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "CH59x_common.h"
#define RB_UC_DEV_PU_EN 0x20
#define RB_UC_INT_BUSY 8
#define RB_UC_DMA_EN 1
#define RB_UC_RESET_SIE 4
#define RB_UC_CLR_ALL 2
#define RB_UEP1_RX_EN 0x80
#define RB_UEP1_TX_EN 0x40
#define RB_UEP2_RX_EN 8
#define RB_UEP2_TX_EN 4
#define UEP_R_RES_ACK 0
#define UEP_R_RES_NAK 8
#define UEP_R_RES_STALL 0xC
#define MASK_UEP_R_RES 0xC
#define UEP_T_RES_ACK 0
#define UEP_T_RES_NAK 2
#define UEP_T_RES_STALL 3
#define MASK_UEP_T_RES 3
#define RB_UEP_AUTO_TOG 0x10
#define RB_UEP_R_TOG 0x80
#define RB_UEP_T_TOG 0x40
#define RB_PIN_USB_IE 0x80
#define RB_PIN_USB_DP_PU 0x40
#define RB_UD_PD_DIS 0x80
#define RB_UD_PORT_EN 1
#define RB_UDA_GP_BIT 0x80
#define RB_UIF_TRANSFER 2
#define RB_UIF_BUS_RST 1
#define RB_UIS_SETUP_ACT 0x80
#define RB_UIS_TOG_OK 0x40
#define MASK_UIS_TOKEN 0x30
#define MASK_UIS_ENDP 0xF
#define UIS_TOKEN_OUT 0
#define UIS_TOKEN_IN 0x20
#define RB_UMS_SUSPEND 4
enum { USB_GET_STATUS, USB_CLEAR_FEATURE, USB_SET_ADDRESS = 5, USB_GET_DESCRIPTOR, USB_GET_CONFIGURATION = 8, USB_SET_CONFIGURATION, USB_GET_INTERFACE, USB_SET_INTERFACE };
static uint8_t R8_USB_CTRL, R8_UEP4_1_MOD, R8_UEP2_3_MOD, R8_USB_DEV_AD, R8_UEP0_CTRL, R8_UEP1_CTRL, R8_UEP2_CTRL, R8_USB_INT_FG, R8_USB_INT_ST, R8_UDEV_CTRL, R8_USB_INT_EN, R8_UEP0_T_LEN, R8_UEP2_T_LEN, R8_USB_RX_LEN, R8_USB_MIS_ST;
static uint16_t R16_UEP0_DMA, R16_UEP1_DMA, R16_UEP2_DMA, R16_PIN_ANALOG_IE;
#define GPIOB_ModeCfg(a, b) ((void)0)
uint32_t R32_PA_PIN, R32_PB_PIN, R32_PB_OUT, R32_PB_CLR; uint8_t R8_GLOB_RESET_KEEP; mock_tick *SysTick;
static uint32_t now; uint32_t millis(void) { return now; }
#include "../app/src/usb.c"
static int fails;
#define CHECK(c) do { if (!(c)) { fails++; printf("失败 %d 行: %s\n", __LINE__, #c); } } while (0)
static void fire(uint8_t fg, uint8_t st) { R8_USB_INT_FG = fg; R8_USB_INT_ST = st; usb_poll(); R8_USB_INT_FG = 0; }
/* 控制读：返回收到的总字节数；-1 = STALL */
static int ctl(uint8_t t, uint8_t r, uint16_t v, uint16_t i, uint16_t len, uint8_t *b)
{
    int n = 0, tog = 1; uint8_t s[8] = {t, r, v, v >> 8, i, i >> 8, len, len >> 8};
    memcpy(ep0, s, 8); fire(RB_UIF_TRANSFER, 0x30 | RB_UIS_SETUP_ACT);
    if ((R8_UEP0_CTRL & 3) == UEP_T_RES_STALL) return -1;
    if (!(t & 0x80)) { if (len) { memcpy(ep0, b, len); R8_USB_RX_LEN = len; fire(RB_UIF_TRANSFER, UIS_TOKEN_OUT | RB_UIS_TOG_OK); }
        CHECK(R8_UEP0_T_LEN == 0 && (R8_UEP0_CTRL & 3) == UEP_T_RES_ACK && (R8_UEP0_CTRL & RB_UEP_T_TOG)); fire(RB_UIF_TRANSFER, UIS_TOKEN_IN); return 0; }
    for (;;) { int k = R8_UEP0_T_LEN; CHECK(!!(R8_UEP0_CTRL & RB_UEP_T_TOG) == tog); CHECK((R8_UEP0_CTRL & 3) == UEP_T_RES_ACK); memcpy(b + n, ep0, k); n += k; tog = !tog; fire(RB_UIF_TRANSFER, UIS_TOKEN_IN); if (k < 64 || n >= len) break; }
    R8_USB_RX_LEN = 0; fire(RB_UIF_TRANSFER, UIS_TOKEN_OUT | RB_UIS_TOG_OK); return n;
}
static void host_send(const char *s, int n) { CHECK(!(R8_UEP2_CTRL & UEP_R_RES_NAK)); memcpy(ep2, s, n); R8_USB_RX_LEN = n; fire(RB_UIF_TRANSFER, UIS_TOKEN_OUT | 2 | RB_UIS_TOG_OK); }
int main(void)
{
    uint8_t b[600]; int n, i, l; char big[300], *p, got[900];
    usb_on(); fire(RB_UIF_BUS_RST, 0);
    n = ctl(0x80, 6, 0x100, 0, 64, b); CHECK(n == 18 && b[0] == 18 && b[8] == 0x09 && b[9] == 0x12);
    ctl(0, 5, 7, 0, 0, NULL); CHECK((R8_USB_DEV_AD & 0x7F) == 7);
    CHECK(ctl(0x80, 6, 0x200, 0, 9, b) == 9 && b[2] == 67);
    n = ctl(0x80, 6, 0x200, 0, 255, b); CHECK(n == 67); for (i = l = 0; i < n; i += b[i]) { l++; if (!b[i]) break; } CHECK(i == 67 && l == 10);
    CHECK(ctl(0x80, 6, 0x300, 0, 255, b) == 4); n = ctl(0x80, 6, 0x302, 0x409, 255, b); CHECK(n == b[0] && b[2] == 'M' && b[n - 2] == 'K'); n = ctl(0x80, 6, 0x301, 0x409, 255, b); CHECK(n == 36 && n == b[0]);
    CHECK(ctl(0x80, 6, 0x600, 0, 10, b) == -1); CHECK(ctl(0x80, 6, 0x100, 0, 18, b) == 18);
    CHECK(!usb_active()); ctl(0, 9, 1, 0, 0, NULL); CHECK(usb_active());
    CHECK(ctl(0xA1, 0x21, 0, 0, 7, b) == 7 && b[1] == 0xC2); b[0] = 0x80; ctl(0x21, 0x20, 0, 0, 7, b); CHECK(ctl(0xA1, 0x21, 0, 0, 7, b) == 7 && b[0] == 0x80); CHECK(ctl(0x21, 0x22, 3, 0, 0, NULL) == 0);
    host_send("T 2027 2", 8); CHECK(!usb_line()); host_send(" 6 8 30 0\r\n", 11); CHECK(R8_UEP2_CTRL & UEP_R_RES_NAK); p = usb_line(); CHECK(p && !strcmp(p, "T 2027 2 6 8 30 0")); host_send("?\n", 2); p = usb_line(); CHECK(p && !strcmp(p, "?"));
    memset(big, 'x', sizeof big); for (i = 0; i < 300; i += 60) host_send(big, 60); host_send("\n", 1); CHECK(!usb_line()); host_send("?\n", 2); CHECK((p = usb_line()) && !strcmp(p, "?"));
    for (l = 0; l < 3; l++) { int len = l == 0 ? 10 : l == 1 ? 128 : 400, pk = 0; tx_t = tx_h; tx_busy = tx_zlp = 0; memset(big, 'a' + l, sizeof big); usb_print("%.*s", len > 299 ? 299 : len, big); if (len > 299) usb_print("%.*s", len - 299, big);
        for (n = 0;;) { R8_UEP2_CTRL |= 2; usb_poll(); if (!tx_busy) break; i = R8_UEP2_T_LEN; memcpy(got + n, ep2 + 64, i); n += i; pk++; fire(RB_UIF_TRANSFER, UIS_TOKEN_IN | 2); while (tx_busy) { i = R8_UEP2_T_LEN; memcpy(got + n, ep2 + 64, i); n += i; pk++; fire(RB_UIF_TRANSFER, UIS_TOKEN_IN | 2); } }
        CHECK(n == len && got[0] == 'a' + l && got[n - 1] == 'a' + l); CHECK(pk == len / 64 + 1); }
    R8_USB_MIS_ST = RB_UMS_SUSPEND; now = 6000; usb_poll(); CHECK(!usb_active()); R8_USB_MIS_ST = 0; usb_poll(); CHECK(usb_active()); usb_off(); CHECK(!usb_active());
    printf(fails ? "USB %d 处失败\n" : "USB 枚举与收发 通过\n", fails); return fails != 0;
}
