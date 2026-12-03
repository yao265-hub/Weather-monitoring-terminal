#include "drv_dht22.h"
#include "drv_delay.h"

// 时序参数，单位 us，照 AM2302 手册抄的
#define T_START_LOW_US          2000    // 起始信号拉低的时间，手册要求 >=800us
#define T_RELEASE_US              30    // 放开总线后等传感器响应
#define T_ACK_TIMEOUT_US         150    // 响应低电平 80us，加一点余量
#define T_BIT_LOW_TIMEOUT_US      80    // 每位开头的低电平约 50us
#define T_BIT_HIGH_TIMEOUT_US    110    // 高电平最长 70us
#define T_BIT_ONE_THRESHOLD_US    40    // 高电平超过 40us 判 1，否则判 0

// 引脚切成开漏输出，主机拉低用
static void pin_output(void)
{
    GPIO_InitTypeDef gpio;

    gpio.GPIO_Pin   = DHT22_PIN;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Mode  = GPIO_Mode_Out_OD;
    GPIO_Init(DHT22_PORT, &gpio);
}

// 切成上拉输入，放开总线，靠外部 4.7k 拉高
static void pin_input(void)
{
    GPIO_InitTypeDef gpio;

    gpio.GPIO_Pin   = DHT22_PIN;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Mode  = GPIO_Mode_IPU;
    GPIO_Init(DHT22_PORT, &gpio);
}

// 等总线变成指定电平，超时返回 1
static uint8_t wait_level(uint8_t level, uint16_t timeout_us)
{
    uint16_t start = TIM2->CNT;

    while (GPIO_ReadInputDataBit(DHT22_PORT, DHT22_PIN) != level)
    {
        if ((uint16_t)(TIM2->CNT - start) > timeout_us)
        {
            return 1;
        }
    }
    return 0;
}

void drv_dht22_init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(DHT22_RCC, ENABLE);

    // 平时是输入态，总线被外部上拉保持高电平
    gpio.GPIO_Pin   = DHT22_PIN;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Mode  = GPIO_Mode_IPU;
    GPIO_Init(DHT22_PORT, &gpio);
}

uint8_t drv_dht22_read(dht22_data_t *out)
{
    uint8_t  buf[5] = {0};
    uint8_t  i;
    uint16_t t0;
    uint16_t width;
    uint16_t h;
    int16_t  t;

    if (out == 0)
    {
        return DHT22_ERR_PARAM;
    }

    // 1. 起始信号：拉低 2ms
    pin_output();
    GPIO_ResetBits(DHT22_PORT, DHT22_PIN);
    delay_us(T_START_LOW_US);

    // 2. 放开总线，等传感器响应
    pin_input();
    delay_us(T_RELEASE_US);

    if (wait_level(0, T_ACK_TIMEOUT_US) != 0)    // 传感器拉低 80us
    {
        return DHT22_ERR_NO_ACK;
    }
    if (wait_level(1, T_ACK_TIMEOUT_US) != 0)    // 再拉高 80us
    {
        return DHT22_ERR_TIMEOUT;
    }
    if (wait_level(0, T_ACK_TIMEOUT_US) != 0)    // 高电平结束，进入第 1 位
    {
        return DHT22_ERR_TIMEOUT;
    }

    // 3. 连续读 40 bit，每位的格式都是「低电平 + 一段高电平」
    //    高电平 26~28us 是 0，70us 是 1
    for (i = 0; i < 40; i++)
    {
        if (wait_level(1, T_BIT_LOW_TIMEOUT_US) != 0)   // 等低电平结束
        {
            return DHT22_ERR_TIMEOUT;
        }

        t0 = TIM2->CNT;
        if (wait_level(0, T_BIT_HIGH_TIMEOUT_US) != 0)  // 再等高电平结束
        {
            return DHT22_ERR_TIMEOUT;
        }
        width = (uint16_t)(TIM2->CNT - t0);

        buf[i >> 3] <<= 1;
        if (width > T_BIT_ONE_THRESHOLD_US)
        {
            buf[i >> 3] |= 1;
        }
    }

    // 4. 校验：前 4 个字节加起来，取低 8 位
    if ((uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]) != buf[4])
    {
        return DHT22_ERR_CHECKSUM;
    }

    // 5. 解析：湿度 16 位，温度 16 位，温度最高位是符号
    h = ((uint16_t)buf[0] << 8) | buf[1];
    t = (int16_t)(((uint16_t)(buf[2] & 0x7F) << 8) | buf[3]);
    if ((buf[2] & 0x80) != 0)
    {
        t = (int16_t)(-t);
    }

    if ((h > 1000) || (t > 800) || (t < -400))
    {
        return DHT22_ERR_RANGE;
    }

    out->humidity    = h;
    out->temperature = t;

    return DHT22_OK;
}
