/* 梅花易数起卦与签等 */
#ifndef MEIHUA_H
#define MEIHUA_H
#include <stdint.h>
#include "lunar.h"
enum { GRADE_XIAXIA, GRADE_XIA, GRADE_ZHONG, GRADE_ZHONGSHANG, GRADE_SHANG, GRADE_SHANGSHANG };
typedef struct {
    uint8_t up, lo;         /* 上卦、下卦 1–8：乾兑离震巽坎艮坤 */
    uint8_t moving;         /* 动爻 1–6 */
    uint8_t ben, hu, bian;  /* 六爻，bit0 = 初爻，1 = 阳 */
    uint8_t grade;
    uint8_t timed;          /* 1 = 按时间起卦（无随机数） */
    uint8_t has_time;       /* 0 = 起卦时没有有效时间，只用了随机数 */
    uint8_t r[3];
    lunar_t t;
} cast_t;
/* t 可为 NULL（没有有效时间）；r 可为 NULL（按时间起卦） */
void meihua_cast(const lunar_t *t, const uint8_t r[3], cast_t *out);
#endif
