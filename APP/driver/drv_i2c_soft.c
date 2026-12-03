#include "drv_i2c_soft.h"
#include "drv_delay.h"

#include <stdio.h>

// 两个引脚都配成开漏输出：写 1 是放开总线（靠外部上拉拉高），写 0 是拉低。
// 开漏的好处是芯片不会硬拉高，好几个设备挂在一起才不会冲突；
// 而且开漏模式下还能读回引脚的真实电平，判断从机有没有拉低。
#define SCL_H()     GPIO_SetBits(I2C_SCL_PORT, I2C_SCL_PIN)
#define SCL_L()     GPIO_ResetBits(I2C_SCL_PORT, I2C_SCL_PIN)
#define SDA_H()     GPIO_SetBits(I2C_SDA_PORT, I2C_SDA_PIN)
#define SDA_L()     GPIO_ResetBits(I2C_SDA_PORT, I2C_SDA_PIN)
#define SDA_READ()  GPIO_ReadInputDataBit(I2C_SDA_PORT, I2C_SDA_PIN)

static void i2c_dly(void)
{
    delay_us(I2C_DELAY_US);
}

void drv_i2c_init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(I2C_RCC, ENABLE);

    gpio.GPIO_Pin   = I2C_SCL_PIN | I2C_SDA_PIN;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Mode  = GPIO_Mode_Out_OD;
    GPIO_Init(GPIOB, &gpio);

    SCL_H();
    SDA_H();
}

// 起始条件：SCL 是高电平的时候，SDA 从高变低
static void i2c_start(void)
{
    SDA_H();
    i2c_dly();
    SCL_H();
    i2c_dly();
    SDA_L();
    i2c_dly();
    SCL_L();
    i2c_dly();
}

// 停止条件：SCL 是高电平的时候，SDA 从低变高
static void i2c_stop(void)
{
    SDA_L();
    i2c_dly();
    SCL_H();
    i2c_dly();
    SDA_H();
    i2c_dly();
}

// 发一个字节，返回 1 表示从机给了应答
static uint8_t i2c_write_byte(uint8_t b)
{
    uint8_t i;
    uint8_t ack;

    for (i = 0; i < 8; i++)
    {
        // 从最高位开始发
        if ((b & 0x80) != 0)
        {
            SDA_H();
        }
        else
        {
            SDA_L();
        }
        b = (uint8_t)(b << 1);

        i2c_dly();      // 数据先稳定
        SCL_H();        // 从机在这个高电平里采样
        i2c_dly();
        SCL_L();
        i2c_dly();
    }

    // 第 9 个时钟：放开 SDA 交给从机，再读它有没有拉低
    // 拉低就是应答了（ACK 是低电平有效）
    SDA_H();
    i2c_dly();
    SCL_H();
    i2c_dly();
    ack = (SDA_READ() == 0) ? 1 : 0;
    SCL_L();
    i2c_dly();

    return ack;
}

// 读一个字节。ack = 1 表示读完还要继续读，读完要给从机应答
static uint8_t i2c_read_byte(uint8_t ack)
{
    uint8_t i;
    uint8_t b = 0;

    SDA_H();    // 放开 SDA，让从机来驱动

    for (i = 0; i < 8; i++)
    {
        b = (uint8_t)(b << 1);
        i2c_dly();
        SCL_H();
        i2c_dly();
        if (SDA_READ() != 0)
        {
            b |= 1;
        }
        SCL_L();
        i2c_dly();
    }

    // 第 9 个时钟由主机来应答
    if (ack != 0)
    {
        SDA_L();    // 拉低 = ACK，还要下一个字节
    }
    else
    {
        SDA_H();    // 放开 = NACK，读完了
    }
    i2c_dly();
    SCL_H();
    i2c_dly();
    SCL_L();
    i2c_dly();
    SDA_H();

    return b;
}

// 写一个寄存器：设备地址 -> 寄存器地址 -> 数据
uint8_t drv_i2c_write_reg(uint8_t dev, uint8_t reg, uint8_t val)
{
    uint8_t ok;

    i2c_start();
    ok = i2c_write_byte((uint8_t)(dev << 1));    // 最低位 0 表示写
    if (ok != 0)
    {
        ok = i2c_write_byte(reg);
    }
    if (ok != 0)
    {
        ok = i2c_write_byte(val);
    }
    i2c_stop();

    return (ok != 0) ? I2C_OK : I2C_ERR_NACK;
}

// 从 reg 开始连续读 len 个字节
uint8_t drv_i2c_read_regs(uint8_t dev, uint8_t reg, uint8_t *buf, uint8_t len)
{
    uint8_t i;
    uint8_t ok;

    if ((buf == 0) || (len == 0))
    {
        return I2C_ERR_NACK;
    }

    // 先写要读的寄存器地址
    i2c_start();
    ok = i2c_write_byte((uint8_t)(dev << 1));
    if (ok != 0)
    {
        ok = i2c_write_byte(reg);
    }
    if (ok == 0)
    {
        i2c_stop();
        return I2C_ERR_NACK;
    }

    // 重新起始，这次最低位改成 1，表示要读
    i2c_start();
    ok = i2c_write_byte((uint8_t)((dev << 1) | 1));
    if (ok == 0)
    {
        i2c_stop();
        return I2C_ERR_NACK;
    }

    for (i = 0; i < len; i++)
    {
        // 最后一个字节回 NACK，告诉从机别再发了
        buf[i] = i2c_read_byte((i == (uint8_t)(len - 1)) ? 0 : 1);
    }

    i2c_stop();
    return I2C_OK;
}

// 一次事务写「控制字节 + 一串数据」
uint8_t drv_i2c_write_ctrl_buf(uint8_t dev, uint8_t ctrl, const uint8_t *buf, uint16_t len)
{
    uint16_t i;
    uint8_t  ok;

    if ((buf == 0) || (len == 0))
    {
        return I2C_ERR_NACK;
    }

    i2c_start();
    ok = i2c_write_byte((uint8_t)(dev << 1));
    if (ok != 0)
    {
        ok = i2c_write_byte(ctrl);
    }
    if (ok != 0)
    {
        for (i = 0; i < len; i++)
        {
            if (i2c_write_byte(buf[i]) == 0)
            {
                ok = 0;
                break;
            }
        }
    }
    i2c_stop();

    return (ok != 0) ? I2C_OK : I2C_ERR_NACK;
}

// 扫描 0x08~0x77，打印在线设备的地址
void drv_i2c_scan(void)
{
    uint8_t addr;
    uint8_t found = 0;

    printf("I2C scan (SCL=PB6 SDA=PB7) ...\r\n");

    for (addr = 0x08; addr < 0x78; addr++)
    {
        i2c_start();
        if (i2c_write_byte((uint8_t)(addr << 1)) != 0)
        {
            printf("  device found at 0x%02X\r\n", addr);
            found++;
        }
        i2c_stop();
        delay_us(200);
    }

    if (found == 0)
    {
        printf("  nothing found, check wiring\r\n");
    }
    else
    {
        printf("  %u device(s) online\r\n", found);
    }
}
