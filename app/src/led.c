#include "board.h"
#include "i2c.h"
#include "led.h"
static uint8_t on;

void led_on(void)
{
    uint8_t b[128] = {0};
    int i;
    if (on) return;
    R32_PB_OUT |= PIN_LED_SDB;
    DelayUs(100);
    i2c_reg(ADDR_LED, 0xCF, 0xAE);                      /* 复位寄存器 */
    i2c_write(ADDR_LED, 0x01, b, 128);
    for (i = 0; i < 16; i++) b[i] = LED_SL;
    i2c_write(ADDR_LED, 0x90, b, 16);
    i2c_reg(ADDR_LED, 0xA1, LED_GCC);
    i2c_reg(ADDR_LED, 0xA0, 0x11);                      /* 8 SW × 16 CS，正常工作 */
    on = 1;
}

void led_off(void)
{
    R32_PB_CLR = PIN_LED_SDB;
    on = 0;
}

/* 行 r = CS(r+1)，列 c = SW(c+1)；PWM 地址 = 0x10 × 列 + 行 + 1 */
void led_show(fb_t fb)
{
    uint8_t b[128];
    int r, c;
    if (!on) return;                                    /* 电量太低时不点灯，但流程照走 */
    for (c = 0; c < 8; c++)
        for (r = 0; r < 16; r++)
            b[c * 16 + r] = (fb[r][c] * fb[r][c] + 254) / 255;  /* 伽马约 2.0 */
    i2c_write(ADDR_LED, 0x01, b, 128);
}

int led_present(void) { return i2c_write(ADDR_LED, 0xA1, (const uint8_t[]){LED_GCC}, 1); }
