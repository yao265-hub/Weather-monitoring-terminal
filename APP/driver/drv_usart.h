#ifndef __DRV_USART_H
#define __DRV_USART_H

#include "stm32f10x.h"

// USART1 调试串口：PA9 = TX，PA10 = RX，115200 8N1
// printf 在 drv_usart.c 里重定向到了这个串口

void drv_usart1_init(uint32_t baud);
void drv_usart1_send_byte(uint8_t byte);
void drv_usart1_send_buf(const uint8_t *buf, uint16_t len);

#endif
