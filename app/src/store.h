/* 数据闪存：设置（网址前缀、时间是否有效）和最近一次卦。双份轮换，写到一半断电不丢旧数据 */
#ifndef STORE_H
#define STORE_H
#include "../../core/ndef.h"
typedef struct {
    uint32_t sync;              /* 上次校时的时刻（自 2020 年起的秒数），0 = 时间无效 */
    char     url[URL_MAX + 9];
} cfg_t;
extern cfg_t  cfg;
extern cast_t last_cast;
extern uint8_t has_last;
void store_load(void);
int  store_cfg(void);
int  store_cast(void);
#endif
