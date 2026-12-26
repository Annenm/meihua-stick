#include "ndef.h"
#include <string.h>

static const char *const GR[6] = {"下下签", "下签", "中签", "中上签", "上签", "上上签"};
static const char *const TN[9] = {"", "天", "泽", "火", "雷", "风", "水", "山", "地"};

static int put(char *o, int n, int cap, const char *s)
{
    while (*s && n < cap - 1) o[n++] = *s++;
    o[n] = 0;
    return n;
}
static int putn(char *o, int n, int cap, unsigned v)
{
    char b[6]; int i = 5;
    b[5] = 0;
    do b[--i] = '0' + v % 10; while ((v /= 10) && i);
    return put(o, n, cap, b + i);
}

int cast_query(const cast_t *c, char *o, int cap)
{
    int n = put(o, 0, cap, "k=");
    n = putn(o, n, cap, c->up * 100 + c->lo * 10 + c->moving);
    if (c->has_time) {
        n = put(o, n, cap, "&t=");  n = putn(o, n, cap, c->t.branch);
        n = put(o, n, cap, ".");    n = putn(o, n, cap, c->t.month);
        n = put(o, n, cap, ".");    n = putn(o, n, cap, c->t.day);
        n = put(o, n, cap, ".");    n = putn(o, n, cap, c->t.hour);
        if (c->t.leap) n = put(o, n, cap, "&l=1");         /* 闰月，只用于网页显示日期 */
    }
    if (!c->timed) {
        n = put(o, n, cap, "&r=");  n = putn(o, n, cap, c->r[0]);
        n = put(o, n, cap, ".");    n = putn(o, n, cap, c->r[1]);
        n = put(o, n, cap, ".");    n = putn(o, n, cap, c->r[2]);
    }
    return n;
}

int ndef_build(const char *prefix, const cast_t *c, uint8_t out[NDEF_MAX])
{
    char body[URL_MAX + 64];
    uint8_t hdr[3];
    int hl, n, total, i = 0;

    if (prefix && prefix[0]) {
        hdr[0] = 0;
        if (!strncmp(prefix, "https://", 8)) { hdr[0] = 4; prefix += 8; }
        else if (!strncmp(prefix, "http://", 7)) { hdr[0] = 3; prefix += 7; }
        hl = 1;
        if (strlen(prefix) > URL_MAX) return 0;
        n = put(body, 0, sizeof body, prefix);
        if (!strchr(prefix, '#')) n = put(body, n, sizeof body, "#");
        n += cast_query(c, body + n, sizeof body - n);
    } else {
        hdr[0] = 2; hdr[1] = 'z'; hdr[2] = 'h';
        hl = 3;
        n = put(body, 0, sizeof body, "梅花签：");
        n = put(body, n, sizeof body, GR[c->grade]);
        n = put(body, n, sizeof body, "，上");
        n = put(body, n, sizeof body, TN[c->up]);
        n = put(body, n, sizeof body, "下");
        n = put(body, n, sizeof body, TN[c->lo]);
        n = put(body, n, sizeof body, "，第");
        n = putn(body, n, sizeof body, c->moving);
        n = put(body, n, sizeof body, "爻动");
    }
    total = 4 + hl + n;                             /* 短记录：头 4 字节 + 载荷 */
    if (hl + n > 255 || total + 5 > NDEF_MAX) return 0;
    memset(out, 0, NDEF_MAX);
    out[i++] = 0x03;
    if (total < 255) out[i++] = total;
    else { out[i++] = 0xFF; out[i++] = total >> 8; out[i++] = total & 0xFF; }
    out[i++] = 0xD1; out[i++] = 1; out[i++] = hl + n;
    out[i++] = hl == 1 ? 'U' : 'T';
    memcpy(out + i, hdr, hl); i += hl;
    memcpy(out + i, body, n); i += n;
    out[i++] = 0xFE;
    return (i + 15) & ~15;
}
