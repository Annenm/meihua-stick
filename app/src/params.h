/* 所有需要上板调的参数都在这里 */
#ifndef PARAMS_H
#define PARAMS_H
#define FW_VERSION          "0.1"

/* LED 亮度：峰值电流 = 34 mA × GCC/64 × SL/256，每颗平均再除以 8.29 */
#define LED_GCC             0x10        /* 0–0x40 */
#define LED_SL              0xFF        /* 0–0xFF */

/* 摇动识别 */
#define SHAKE_THS_MG        700         /* 去掉重力后的峰值；太难触发就调小 */
#define SHAKE_PEAKS         4           /* 来回几下算摇 */
#define SHAKE_WINDOW_MS     450         /* 相邻两下最长间隔 */
#define SHAKE_END_MS        450         /* 停多久算摇完 */
#define SHAKE_MIN_MS        900
#define SHAKE_MAX_MS        6000

/* 拿起唤醒：1 格 = 31 mg。连续几次拿起都没摇就调钝一格，摇过一次恢复 */
#define WAKE_THS_MIN        4
#define WAKE_THS_MAX        8
#define WAKE_FALSE_N        3

#define WAIT_MS             8000        /* 拿起后等摇动的时间 */
#define LINGER_MS           4000        /* 签等熄灭后，还能直接再摇的时间 */
#define USB_BATT_MS         10000       /* 插上 USB 显示电量的时间 */
#define KEY_LONG_MS         1000
#define XIAXIA_HOLD_MS      3000        /* “下下签”多停一会儿，等人把签倒过来（否极泰来） */
#define FLIP_MG             350         /* 签身方向的重力要超过它才判断倒没倒过来 */
#define AGAIN_N             3           /* 一分钟内摇到第几次，先摇头（再三渎） */
#define AGAIN_S             60
#define NFC_SHOW_DELAY_MS   400         /* 手机靠近后多久重放卦象，先让手机读完 */

/* 电池（mV）。BAT_CAL 按万用表实测修正，单位千分之一 */
#define BAT_CAL             0
#define BAT_LOW_MV          3550        /* 起卦后闪低电量图标 */
#define BAT_CUT_MV          3350        /* 低于此值不再点灯 */

/* 晶振内部负载电容：Y1 8 pF、Y2 12.5 pF 的估算值，走时偏差大就调 Y2 */
#define HSE_CAP             HSECap_12p
#define LSE_CAP             LSECap_21p
#endif
