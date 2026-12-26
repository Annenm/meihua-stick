/* USB 虚拟串口（CDC-ACM），主循环轮询，不用中断 */
#ifndef USB_H
#define USB_H
void usb_on(void);
void usb_off(void);
void usb_poll(void);
int  usb_active(void);              /* 已被电脑识别（电脑休眠时也算） */
char *usb_line(void);               /* 收到一整行时返回它（不含换行），否则 NULL */
void usb_print(const char *fmt, ...);
#endif
