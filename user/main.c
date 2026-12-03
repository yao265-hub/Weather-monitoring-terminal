#include "stm32f10x.h"
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "drv_delay.h"
#include "drv_usart.h"
#include "drv_dht22.h"
#include "drv_i2c_soft.h"
#include "drv_bmp280.h"
#include "drv_oled.h"
#include "app_main.h"

// 温湿度气压采集 + OLED 显示
int main(void)
{
    SystemInit();
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

    drv_delay_init();
    drv_usart1_init(115200);

    printf("\r\nstart\r\n");

    drv_dht22_init();
    drv_i2c_init();
    app_led_init();

    // 先扫一下总线，看看两个设备在不在
    drv_i2c_scan();

    drv_oled_init();
    drv_bmp280_init();

    app_main_create_tasks();

    vTaskStartScheduler();

    while (1)
    {
    }
}
