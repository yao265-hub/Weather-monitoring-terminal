#ifndef __DRV_DHT22_H
#define __DRV_DHT22_H

#include "stm32f10x.h"

// DHT22 / AM2302 温湿度传感器，单总线
// 接线：VCC -> 3.3V，DATA -> PB1（要接 4.7k 上拉到 3.3V），GND -> GND
// 换引脚只改下面三行

#define DHT22_PORT      GPIOB
#define DHT22_PIN       GPIO_Pin_1
#define DHT22_RCC       RCC_APB2Periph_GPIOB

// 返回值
#define DHT22_OK              0
#define DHT22_ERR_NO_ACK      1    // 发了起始信号，传感器没响应
#define DHT22_ERR_TIMEOUT     2    // 等电平超时
#define DHT22_ERR_CHECKSUM    3    // 校验和对不上
#define DHT22_ERR_RANGE       4    // 数值超出量程
#define DHT22_ERR_PARAM       5    // 传进来空指针

typedef struct
{
    int16_t  temperature;   // 0.1 度，253 表示 25.3℃
    uint16_t humidity;      // 0.1 %，652 表示 65.2%
} dht22_data_t;

void    drv_dht22_init(void);
uint8_t drv_dht22_read(dht22_data_t *out);

#endif
