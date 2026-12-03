#ifndef __DRV_BMP280_H
#define __DRV_BMP280_H

#include "stm32f10x.h"

// GY-BMP280 气压传感器，I2C 接口
// 只对外给气压：芯片内部的温度通道还在测，但结果只用来补偿气压，不返回给上层
// 供电必须 5V：模块上的 LDO 压差不够，接 3.3V 时芯片其实是欠压的，扫不到地址
// 地址：SDO 接 GND 是 0x76，接 VCC 是 0x77

#define BMP280_I2C_ADDR     0x76
#define BMP280_CHIP_ID_REG  0xD0
#define BMP280_CHIP_ID_VAL  0x58

#define BMP280_OK           0
#define BMP280_ERR_ID       1    // 芯片 ID 不是 0x58
#define BMP280_ERR_I2C      2    // I2C 没应答
#define BMP280_ERR_PARAM    3

typedef struct
{
    uint32_t pressure;    // 帕，100350 就是 1003.50 hPa
} bmp280_data_t;

uint8_t drv_bmp280_init(void);
uint8_t drv_bmp280_read(bmp280_data_t *out);

#endif
