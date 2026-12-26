/* NT3H2111：每次起卦后把新的链接写进标签。手机在场时不碰 I2C，等它离开再写 */
#ifndef NFC_H
#define NFC_H
#include "../../core/ndef.h"
int  nfc_present(void);
void nfc_set(const char *prefix, const cast_t *c);
void nfc_restore(const char *prefix, const cast_t *c);  /* 开机时核对标签，不一致才写 */
void nfc_poll(void);
int  nfc_busy(void);            /* 还有没写完、且现在能写的内容 */
int  nfc_pending(void);
#endif
