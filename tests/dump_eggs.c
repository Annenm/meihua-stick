/* 把彩蛋画面导出成 JSON（每 50 ms 一帧，每颗灯两位十六进制），给预览页用 */
#include <stdio.h>
#include <string.h>
#include "../core/anim.h"
static fb_t f;
static void out(int last) { int i; printf("\""); for (i = 0; i < 128; i++) printf("%02x", f[i / 8][i % 8]); printf(last ? "\"]" : "\","); }
int main(void)
{
    int t; cast_t c; memset(&c, 0, sizeof c); c.grade = GRADE_XIAXIA;
    printf("{\"wait\":["); for (t = 0; t < 8000; t += 50) { anim_wait(t, f); out(t == 7950); }
    printf(",\"face\":["); for (t = 0; t < ANIM_FACE_MS; t += 50) { anim_face(t, f); out(t + 50 >= ANIM_FACE_MS); }
    printf(",\"year\":["); for (t = 0; t < ANIM_NEWYEAR_MS; t += 50) { anim_newyear(8, t, f); out(t + 50 >= ANIM_NEWYEAR_MS); }
    printf(",\"xia\":["); for (t = 0; t < 1500; t += 50) { anim_cast(&c, ANIM_GRADE + t, f); out(t == 1450); }
    printf(",\"flip\":["); for (t = 0; t < ANIM_FLIP_MS; t += 50) { anim_flip(t, f); out(t + 50 >= ANIM_FLIP_MS); }
    printf("}"); return 0;
}
