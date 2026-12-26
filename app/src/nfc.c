#include "board.h"
#include "i2c.h"
#include "nfc.h"
#include <string.h>

static uint8_t  img[NDEF_MAX];
static uint8_t  blocks;         /* 要写的块数，0 = 没有任务 */
static uint8_t  step, tries;
static uint32_t next;
static uint8_t  check;          /* 开机：先和标签里的比，一样就不写 */
static uint8_t  settling;       /* 刚发出一次写入，标签还在写 EEPROM，不能断它的电 */

static int writing(void)
{
    if (settling && (int32_t)(millis() - next) >= 0) settling = 0;
    return settling;
}

int nfc_present(void)
{
    uint8_t b[16];
    while (writing()) wdt_feed();                       /* 标签还在写 EEPROM，不能打扰 */
    return !nfc_field() && i2c_read(ADDR_NFC, 0x00, b, 16, 1);
}

void nfc_set(const char *prefix, const cast_t *c)
{
    int n = ndef_build(prefix, c, img);
    if (!n) n = ndef_build("", c, img);
    blocks = n / 16;
    step = tries = check = 0;
    if (!writing()) next = millis();
}

/* 开机时用：上次可能写到一半就复位了 */
void nfc_restore(const char *prefix, const cast_t *c) { nfc_set(prefix, c); check = 1; }

static int same(void)
{
    uint8_t b[16];
    int i;
    for (i = 0; i < blocks; i++)
        if (!i2c_read(ADDR_NFC, 1 + i, b, 16, 1) || memcmp(b, img + 16 * i, 16)) return 0;
    return 1;
}

/* 出厂时 CC 全 0，手机不认；补成 E1 10 6D 00。块 0 的第 0 字节写入时是 I2C 地址，必须写 AA */
static int fix_cc(int *wrote)
{
    uint8_t b[16];
    *wrote = 0;
    if (!i2c_read(ADDR_NFC, 0x00, b, 16, 1) || b[0] != 0x04) return 0;     /* 第 0 字节永远读作 04；不是就说明没读对，绝不能写回去 */
    if (b[12] == 0xE1 && b[13] == 0x10 && b[14] == 0x6D && b[15] == 0x00) return 1;
    if (b[10] | b[11]) return 1;                        /* 已被锁定，不动 */
    b[0] = ADDR_NFC << 1;
    b[12] = 0xE1; b[13] = 0x10; b[14] = 0x6D; b[15] = 0x00;
    *wrote = 1;
    return i2c_write(ADDR_NFC, 0x00, b, 16);
}

/* 顺序：CC → 块 1 写成空消息 → 块 2…n → 最后写块 1。中途被读到也只会是空标签，不会是半截链接 */
void nfc_poll(void)
{
    uint32_t now = millis();
    static const uint8_t empty[16] = {0x03, 0x00, 0xFE};
    int ok, wrote = 1;

    if (writing() || !blocks || tries >= 5 || (int32_t)(now - next) < 0) return;
    if (nfc_field()) { step = 0; next = now + 300; return; }
    if (step == 0) {
        ok = fix_cc(&wrote);
        if (ok && !wrote && check && same()) { blocks = check = 0; return; }
        if (ok && !wrote) check = 0;
    }
    else if (step == 1)      ok = i2c_write(ADDR_NFC, 1, empty, 16);
    else if (step <= blocks) ok = i2c_write(ADDR_NFC, step, img + 16 * (step - 1), 16);
    else                     ok = i2c_write(ADDR_NFC, 1, img, 16);
    now = millis();
    settling = wrote;
    next = now + (wrote ? 8 : 0);                       /* EEPROM 每块写入约 4 ms */
    if (!ok) { tries++; step = 0; next = now + 200; return; }
    if (step++ > blocks) blocks = 0;
}

int nfc_pending(void) { return blocks != 0; }
int nfc_busy(void)
{
    if (writing()) return 1;
    if (!blocks) return 0;
    if (nfc_field()) return 0;
    if (tries >= 5) { tries = 0; return 0; }            /* 本次放弃，下次醒来再试 */
    return 1;
}
