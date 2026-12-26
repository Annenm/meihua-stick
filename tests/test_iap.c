/* 引导程序的升级流程：跑真正的 iap.c，在每一步断电或出错，检查残缺的 APP 绝不会被当成有效 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <setjmp.h>
#define __CH59x_COMMON_H__
typedef uint8_t *PUINT8; typedef uint32_t *PUINT32; typedef volatile uint32_t mock_v;
typedef struct { uint8_t bRequestType, bRequest; uint16_t wValue, wIndex, wLength; } *PUSB_SETUP_REQ;
enum { USB_GET_STATUS, USB_CLEAR_FEATURE, USB_SET_ADDRESS = 5, USB_GET_DESCRIPTOR, USB_GET_CONFIGURATION = 8, USB_SET_CONFIGURATION, USB_GET_INTERFACE, USB_DESCR_TYP_DEVICE = 1, USB_DESCR_TYP_CONFIG, USB_DESCR_TYP_STRING };
enum { USB_REQ_TYP_MASK = 0x60, USB_REQ_TYP_STANDARD = 0, USB_REQ_RECIP_MASK = 0x1F, USB_REQ_RECIP_ENDP = 2 };
enum { RB_UIF_TRANSFER = 2, RB_UIF_BUS_RST = 1, RB_UIF_SUSPEND = 4, RB_U_IS_NAK = 0x80, MASK_UIS_TOKEN = 0x30, MASK_UIS_ENDP = 15, UIS_TOKEN_IN = 0x20, UIS_TOKEN_OUT = 0, RB_UIS_TOG_OK = 0x40, RB_UIS_SETUP_ACT = 0x80 };
enum { RB_UEP_R_TOG = 0x80, RB_UEP_T_TOG = 0x40, RB_UEP_AUTO_TOG = 0x10, UEP_R_RES_ACK = 0, UEP_R_RES_STALL = 12, UEP_T_RES_ACK = 0, UEP_T_RES_NAK = 2, UEP_T_RES_STALL = 3, MASK_UEP_T_RES = 3, MASK_UEP_R_RES = 12, RB_UDA_GP_BIT = 0x80, RB_UC_RESET_SIE = 4, RB_PIN_USB_IE = 0x80, RB_PIN_USB_DP_PU = 0x40, GPIO_Pin_7 = 128 };
static uint8_t R8_USB_INT_FG, R8_USB_INT_ST, R8_UEP0_CTRL, R8_UEP2_CTRL, R8_UEP0_T_LEN, R8_UEP2_T_LEN, R8_USB_RX_LEN, R8_USB_DEV_AD, R8_USB_CTRL; static uint16_t R16_PIN_ANALOG_IE; static uint32_t R32_PB_CLR;
#define DelayMs(a) ((void)0)
static uint8_t fl[0x70000]; static int ops, die = -1, bad_op = -1, jumped, hit; static jmp_buf power;
#define ERASED 0xF5F9BDA9u                                /* 擦除后用指针读到的值，不是全 FF */
static void op(void) { if (ops++ == die) longjmp(power, 1); }
static uint32_t FLASH_ROM_ERASE(uint32_t a, uint32_t n) { uint32_t i; if (a < 0x1000 || a + n > 0x70000) { puts("擦除越界"); exit(1); } if (ops == bad_op) { ops++; hit = 1; return 1; } for (i = 0; i < n; i += 4096) { op(); for (uint32_t k = 0; k < 4096; k += 4) *(uint32_t *)(fl + a + i + k) = ERASED; } return 0; }
static uint32_t FLASH_ROM_WRITE(uint32_t a, void *p, uint32_t n) { uint32_t i; if (a < 0x1000 || a + n > 0x70000) { puts("写入越界"); exit(1); } if (ops == bad_op) { ops++; hit = 1; n = n > 8 ? n - 8 : 0; } for (i = 0; i < n; i += 64) { op(); memcpy(fl + a + i, (uint8_t *)p + i, n - i < 64 ? n - i : 64); } return 0; }   /* 悄悄少写，返回值却是成功 */
static uint32_t FLASH_ROM_VERIFY(uint32_t a, void *p, uint32_t n) { return memcmp(fl + a, p, n) != 0; }
#include "../iap/src/iap.h"
#undef jumpApp
#undef APP_OK
#define APP_OK() (*(uint32_t *)(fl + APP_CODE_START_ADDR) == APP_MARK)
static void jumpApp(void) { jumped = 1; }
#include "../iap/src/iap.c"

static uint8_t img[27000]; static int fails;
#define CHECK(c, ...) do { if (!(c) && fails++ < 10) { printf("失败 %d 行: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
static int cmd(const uint8_t *p, int n) { memset(&g_iap_cmd, 0, sizeof g_iap_cmd); memcpy(&g_iap_cmd, p, n); myDevEP2_OUT_Deal(n); return EP2_Databuf[64]; }
/* 照上位机的顺序：擦除、编程、（空包收尾）、校验、结束；vmax = 只校验这么多字节 */
static int host(int len, int vmax, int stop_on_err)
{
    uint8_t b[64]; int i, r = 0;
    b[0] = 0x81; b[1] = 0; b[2] = 0; b[3] = 0x10; b[4] = b[5] = 0; r |= cmd(b, 6); if (r && stop_on_err) return r;
    for (i = 0; i < len; i += 60) { int k = len - i < 60 ? len - i : 60; b[0] = 0x80; b[1] = k; memcpy(b + 2, img + i, k); r |= cmd(b, k + 2); if (r && stop_on_err) return r; }
    b[0] = 0x80; b[1] = 0; r |= cmd(b, 2);
    for (i = 0; i < len && i < vmax; i += 56) { int k = len - i < 56 ? len - i : 56; uint32_t a = 0x1000 + i; b[0] = 0x82; b[1] = k; memcpy(b + 2, &a, 4); memcpy(b + 6, img + i, k); r |= cmd(b, k + 6); }
    b[0] = 0x83; b[1] = 2; b[2] = b[3] = 0; cmd(b, 4); return r;
}
static void reboot(void) { ops = 0; die = bad_op = -1; jumped = 0; g_buf_write_ptr = 0; g_flash_write_ptr = 0; g_first_pending = g_bad = g_verified = 0; }
static int whole(int len) { return !memcmp(fl + 0x1000, img, len); }
int main(void)
{
    int i, n, len = 26836, total; srand(1); for (i = 0; i < (int)sizeof img; i++) img[i] = rand(); *(uint32_t *)img = APP_MARK;
    for (i = 0; i < 0x70000; i += 4) *(uint32_t *)(fl + i) = ERASED;
    CHECK(!APP_OK(), "只烧引导程序时，空的 APP 被当成有效");
    reboot(); CHECK(!host(len, len, 1) && jumped && APP_OK() && whole(len), "正常升级"); total = ops;
    for (i = 0; i < total; i++) { reboot(); die = i; if (!setjmp(power)) host(len, len, 1); CHECK(!jumped && (!APP_OK() || whole(len)), "第 %d/%d 步断电后，残缺的 APP 被当成有效", i, total);
        reboot(); if (i % 40 == 0) CHECK(!host(len, len, 1) && jumped && whole(len), "第 %d 步断电后不能再次升级", i); }
    for (i = n = 0; i < total; i++) { reboot(); bad_op = i; hit = 0; host(len, len, 0); if (hit) { n++; CHECK(!(jumped || APP_OK()) || whole(len), "第 %d 步写坏，仍然启动", i); } }
    reboot(); host(len, len, 1); reboot(); *(uint32_t *)img = 0x0040006F; host(len, len, 1); CHECK(!jumped && !APP_OK(), "没有标记的文件（别的程序）也启动了");
    { uint8_t b[64] = {0x80, 60}; reboot(); for (i = 0; i < 10; i++) cmd(b, 62); CHECK(!jumped, "没擦除就编程"); }
    printf("升级保护：断电 %d 个时刻，写坏 %d 个时刻，%s\n", total, n, fails ? "没有通过" : "通过"); return fails != 0;
}
