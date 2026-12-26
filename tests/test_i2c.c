/* 软件 I2C：总线被拉死时要很快返回失败，放开后要能恢复 */
#include <stdio.h>
#include "CH59x_common.h"
static uint64_t cyc; static int stuck_scl, stuck_sda, bits; static uint32_t dir;
#define R32_PA_DIR (*reg())
static uint32_t *reg(void) { cyc += 6; return &dir; }
static uint32_t R32_PA_OUT; uint32_t R32_PB_PIN; static uint32_t clr_;
#define R32_PA_CLR clr_
static uint32_t pins(void) { static uint32_t was; uint32_t scl = !(dir & (1u<<12)) && !stuck_scl, sda; cyc += 6;
    sda = !(dir & (1u<<14)) && !stuck_sda; if (scl && !was) { bits++; if (stuck_sda > 1) stuck_sda--; else if (stuck_sda == 1 && 0) stuck_sda = 0; } was = scl; return (scl ? 1u<<12 : 0) | (sda ? 1u<<14 : 0); }
#define R32_PA_PIN pins()
#define ticks() ((uint32_t)(cyc += 4))
#define BOARD_H
#define PIN_SCL GPIO_Pin_12
#define PIN_SDA GPIO_Pin_14
#define PIN_I2C_VCC GPIO_Pin_15
void delay_ms(uint32_t t) { cyc += 60000 * t; } void DelayUs(uint32_t t) { cyc += 60 * t; }
#include "../app/src/i2c.c"
int main(void)
{
    uint8_t b[128] = {0}; int fails = 0, k; double ms, worst = 0;
#define CHECK(c, m) do { if (!(c)) { fails++; printf("失败: %s\n", m); } } while (0)
    i2c_on(); CHECK(!i2c_write(0x34, 1, b, 128), "没有芯片应答却算成功");
    for (k = 1; k < 4; k++) { stuck_scl = k & 1; stuck_sda = k >> 1; cyc = 0; CHECK(!i2c_write(0x34, 1, b, 128), "总线拉死时写入算成功"); CHECK(!i2c_read(0x55, 0, b, 16, 1), "总线拉死时读取算成功"); ms = cyc / 60e3; if (ms > worst) worst = ms; }
    CHECK(worst < 20, "卡得太久"); stuck_scl = stuck_sda = 0; recover(); CHECK(!bad && SDA_IN(), "放开后没有恢复");
    printf("I2C 总线拉死：最长 %.1f ms 返回，%s\n", worst, fails ? "没有通过" : "通过"); return fails != 0;
}
