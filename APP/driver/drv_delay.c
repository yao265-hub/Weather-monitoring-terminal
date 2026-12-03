#include "drv_delay.h"

// 计数器的最大值，超过就溢出重新从 0 开始
#define TIM2_MAX_US   0xFFFF

void drv_delay_init(void)
{
    TIM_TimeBaseInitTypeDef tim;

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

    TIM_TimeBaseStructInit(&tim);
    tim.TIM_Period        = TIM2_MAX_US;
    tim.TIM_Prescaler     = (uint16_t)((SystemCoreClock / 1000000) - 1);   // 72MHz 分频到 1MHz
    tim.TIM_ClockDivision = 0;
    tim.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM2, &tim);

    TIM_SetCounter(TIM2, 0);
    TIM_Cmd(TIM2, ENABLE);
}

void delay_us(uint16_t nus)
{
    uint16_t start = TIM2->CNT;

    if (nus == 0)
    {
        return;
    }

    // 用无符号数相减，计数器溢出回绕也能算对
    while ((uint16_t)(TIM2->CNT - start) < nus)
    {
    }
}

void delay_ms(uint16_t nms)
{
    while (nms--)
    {
        delay_us(1000);
    }
}
