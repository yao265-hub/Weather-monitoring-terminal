#ifndef __DRV_DELAY_H
#define __DRV_DELAY_H

#include "stm32f10x.h"

// 微秒延时，用 TIM2 自由运行的 1MHz 计数器（不能用 SysTick，
// 它被 FreeRTOS 当成 1ms 节拍源，而且读 DHT22 时要关中断
void drv_delay_init(void);
void delay_us(uint16_t nus);   // 最长 65535us
void delay_ms(uint16_t nms);

// 读当前计数值，量脉宽的时候用
static __inline uint16_t drv_delay_now(void)
{
    return TIM2->CNT;
}

#endif
