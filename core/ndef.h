/* 生成写进 NFC 标签的数据。有网址前缀：网址记录，手机碰一下弹出网页，每次起卦都不同；
 * 没有前缀：文字记录（部分安卓手机会显示，iPhone 不弹出） */
#ifndef NDEF_H
#define NDEF_H
#include "meihua.h"
#define URL_MAX   160           /* 前缀最长字节数，不含结尾 0 */
#define NDEF_MAX  256
/* 本卦结果，如 "k=452&t=8.1.1.5&r=3.13.5"，返回长度 */
int cast_query(const cast_t *c, char *out, int cap);
/* 返回字节数（含 TLV 头和 0xFE 结尾，补 0 到 16 的倍数）；放不下返回 0 */
int ndef_build(const char *prefix, const cast_t *c, uint8_t out[NDEF_MAX]);
#endif
