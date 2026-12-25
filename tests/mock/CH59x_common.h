/* 电脑端替身：只提供 app/src 里用到的寄存器和函数 */
#ifndef MOCK_CH59X
#define MOCK_CH59X
#include <stdint.h>
#include <stddef.h>
#define __HIGH_CODE
#define __INTERRUPT
#define GPIO_Pin_4 (1u<<4)
#define GPIO_Pin_7 (1u<<7)
#define GPIO_Pin_8 (1u<<8)
#define GPIO_Pin_9 (1u<<9)
#define GPIO_Pin_10 (1u<<10)
#define GPIO_Pin_11 (1u<<11)
#define GPIO_Pin_12 (1u<<12)
#define GPIO_Pin_13 (1u<<13)
#define GPIO_Pin_14 (1u<<14)
#define GPIO_Pin_15 (1u<<15)
#define GPIO_Pin_22 (1u<<22)
extern uint32_t R32_PA_PIN, R32_PB_PIN, R32_PB_OUT, R32_PB_CLR;
extern uint8_t R8_GLOB_RESET_KEEP;
typedef struct { uint64_t CNT; } mock_tick;
extern mock_tick *SysTick;
void DelayUs(uint32_t);
void SYS_DisableAllIrq(uint32_t *); void SYS_RecoverIrq(uint32_t);
uint32_t EEPROM_ERASE(uint32_t a, uint32_t n); uint32_t EEPROM_WRITE(uint32_t a, void *p, uint32_t n); uint32_t EEPROM_READ(uint32_t a, void *p, uint32_t n);
void GET_UNIQUE_ID(uint8_t *);
uint32_t RTC_GetCycle32k(void);
#define RTC_MAX_COUNT 0xA8C00000u
void RTC_InitTime(uint16_t, uint16_t, uint16_t, uint16_t, uint16_t, uint16_t);
void RTC_GetTime(uint16_t *, uint16_t *, uint16_t *, uint16_t *, uint16_t *, uint16_t *);
#endif
