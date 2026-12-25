#include "board.h"
#include "store.h"
#include <string.h>

cfg_t cfg;
cast_t last_cast;
uint8_t has_last;

typedef struct { uint32_t magic, seq; cfg_t c; uint32_t crc; } cfg_rec;             /* ≤ 256，页 0、1 */
typedef struct { uint32_t magic, seq; cast_t c; uint32_t crc; } __attribute__((aligned(32))) cast_rec;  /* 页 2、3 */
typedef char chk1[sizeof(cfg_rec) <= 256 ? 1 : -1];
typedef char chk2[256 % sizeof(cast_rec) == 0 ? 1 : -1];
#define MAGIC_CFG   0x4D484331
#define MAGIC_CAST  0x4D484B31
#define SLOTS       (512 / (int)sizeof(cast_rec))
static uint32_t cfg_seq, cast_seq;
static int cast_slot = -1;

static uint32_t crc(const void *p, int n)
{
    const uint8_t *b = p; uint32_t c = ~0u; int i;
    while (n--) for (c ^= *b++, i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88320 : 0);
    return ~c;
}
static int fl_write(uint32_t a, void *p, int n, int erase)
{
    uint32_t irq, r = 0;
    wdt_feed();
    SYS_DisableAllIrq(&irq);
    if (erase) r = EEPROM_ERASE(a, 256);
    if (!r) r = EEPROM_WRITE(a, p, n);
    SYS_RecoverIrq(irq);
    wdt_feed();
    return !r;
}

void store_load(void)
{
    cfg_rec g; cast_rec k; int i;
    for (i = 0; i < 2; i++) {
        EEPROM_READ(i * 256, &g, sizeof g);
        if (g.magic == MAGIC_CFG && g.crc == crc(&g, offsetof(cfg_rec, crc)) && g.seq > cfg_seq) {
            cfg_seq = g.seq; cfg = g.c; cfg.url[sizeof cfg.url - 1] = 0;
        }
    }
    for (i = 0; i < SLOTS; i++) {
        EEPROM_READ(512 + i * sizeof k, &k, sizeof k);
        if (k.magic == MAGIC_CAST && k.crc == crc(&k, offsetof(cast_rec, crc)) && k.seq > cast_seq) {
            cast_seq = k.seq; cast_slot = i; last_cast = k.c; has_last = 1;
        }
    }
}

int store_cfg(void)
{
    cfg_rec g;
    memset(&g, 0, sizeof g);
    g.magic = MAGIC_CFG; g.seq = ++cfg_seq; g.c = cfg;
    g.crc = crc(&g, offsetof(cfg_rec, crc));
    return fl_write((g.seq & 1) * 256, &g, sizeof g, 1);
}

int store_cast(void)
{
    cast_rec k, r;
    int tries;
    memset(&k, 0, sizeof k);
    k.magic = MAGIC_CAST; k.c = last_cast;
    for (tries = 0; tries < 3; tries++) {
        k.seq = ++cast_seq;
        k.crc = crc(&k, offsetof(cast_rec, crc));
        cast_slot = (cast_slot + 1) % SLOTS;
        if (tries) cast_slot = cast_slot < SLOTS / 2 ? SLOTS / 2 : 0;       /* 上次写坏了：换到另一页的开头 */
        fl_write(512 + cast_slot * sizeof k, &k, sizeof k, cast_slot % (SLOTS / 2) == 0);
        EEPROM_READ(512 + cast_slot * sizeof k, &r, sizeof r);
        if (!memcmp(&k, &r, sizeof k)) return 1;
    }
    return 0;
}
