#ifndef __DRV_I2C_SOFT_H
#define __DRV_I2C_SOFT_H

#include "stm32f10x.h"

// 软件模拟 I2C：SCL = PB6，SDA = PB7
// 没用 F103 的硬件 I2C，因为它在通信出错时 BUSY 标志会卡住，只能复位外设；
// 软件模拟没有这个问题，代价是占一点 CPU
// 两条线都要接上拉，OLED 和 BMP280 模块板上都自带 4.7k

#define I2C_SCL_PORT    GPIOB
#define I2C_SCL_PIN     GPIO_Pin_6
#define I2C_SDA_PORT    GPIOB
#define I2C_SDA_PIN     GPIO_Pin_7
#define I2C_RCC         RCC_APB2Periph_GPIOB

// 每次延时 5us
#define I2C_DELAY_US    5

#define I2C_OK          0
#define I2C_ERR_NACK    1

void    drv_i2c_init(void);

// 写单个寄存器
uint8_t drv_i2c_write_reg(uint8_t dev, uint8_t reg, uint8_t val);

// 从 reg 开始连续读 len 个字节
uint8_t drv_i2c_read_regs(uint8_t dev, uint8_t reg, uint8_t *buf, uint8_t len);

// 一次写「控制字节 + 一串数据」，OLED 刷屏用
uint8_t drv_i2c_write_ctrl_buf(uint8_t dev, uint8_t ctrl, const uint8_t *buf, uint16_t len);

// 扫描 0x08~0x77，打印在线设备的地址
void    drv_i2c_scan(void);

#endif
