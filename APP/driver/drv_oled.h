#ifndef __DRV_OLED_H
#define __DRV_OLED_H

#include "stm32f10x.h"

// SSD1306 0.96 寸 OLED，128x64，I2C 接口
// 用法：先用下面的函数往显存里画，最后调一次 drv_oled_refresh() 整屏刷新
// 显存 1024 字节放在静态区，不占堆
// 模块背面标 0x78 的是写地址，7 位地址就是 0x3C

#define OLED_I2C_ADDR   0x3C
#define OLED_WIDTH      128
#define OLED_PAGES      8

void drv_oled_init(void);
void drv_oled_clear(void);
void drv_oled_refresh(void);

// 在第 page 页、第 x 列显示一个 8x16 字符，会占 page 和 page+1 两页
void drv_oled_char(uint8_t page, uint8_t x, char c);

// 从 page 页、x 列开始显示字符串，一行最多 16 个字符
void drv_oled_str(uint8_t page, uint8_t x, const char *s);

// 直接点一个像素，画图标用
void drv_oled_pixel(uint8_t x, uint8_t y, uint8_t on);

#endif
