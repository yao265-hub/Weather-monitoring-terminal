#include "drv_bmp280.h"
#include "drv_i2c_soft.h"
#include "drv_delay.h"

// 寄存器地址，见手册 Table 4
#define REG_CALIB       0x88
#define REG_CTRL_MEAS   0xF4
#define REG_CONFIG      0xF5
#define REG_PRESS_MSB   0xF7
#define REG_RESET       0xE0

// 校准参数，每颗芯片出厂时都不一样，初始化的时候读一次
static uint16_t dig_T1;
static int16_t  dig_T2;
static int16_t  dig_T3;
static uint16_t dig_P1;
static int16_t  dig_P2;
static int16_t  dig_P3;
static int16_t  dig_P4;
static int16_t  dig_P5;
static int16_t  dig_P6;

// 手册里的补偿代码用 t_fine 存温度中间值，算气压的时候要用到
static int32_t t_fine;

uint8_t drv_bmp280_init(void)
{
    uint8_t buf[24];
    uint8_t id;

    // 1. 读芯片 ID，BMP280 应该是 0x58
    if (drv_i2c_read_regs(BMP280_I2C_ADDR, BMP280_CHIP_ID_REG, &id, 1) != I2C_OK)
    {
        return BMP280_ERR_I2C;
    }
    if (id != BMP280_CHIP_ID_VAL)
    {
        return BMP280_ERR_ID;
    }

    // 2. 软复位，0xB6 是手册规定的复位命令
    drv_i2c_write_reg(BMP280_I2C_ADDR, REG_RESET, 0xB6);
    delay_ms(10);

    // 3. 0x88 开始的 24 个字节是校准参数，一次读完，低字节在前
    if (drv_i2c_read_regs(BMP280_I2C_ADDR, REG_CALIB, buf, 24) != I2C_OK)
    {
        return BMP280_ERR_I2C;
    }

    dig_T1 = (uint16_t)((buf[1] << 8) | buf[0]);
    dig_T2 = (int16_t)((buf[3] << 8) | buf[2]);
    dig_T3 = (int16_t)((buf[5] << 8) | buf[4]);

    dig_P1 = (uint16_t)((buf[7] << 8) | buf[6]);
    dig_P2 = (int16_t)((buf[9] << 8) | buf[8]);
    dig_P3 = (int16_t)((buf[11] << 8) | buf[10]);
    dig_P4 = (int16_t)((buf[13] << 8) | buf[12]);
    dig_P5 = (int16_t)((buf[15] << 8) | buf[14]);
    dig_P6 = (int16_t)((buf[17] << 8) | buf[16]);
    // 后面 6 个字节是 P7~P9，32 位补偿公式用不到，不管它

    // 4. 配置：滤波 x16；温度 x2、气压 x16、正常模式
    drv_i2c_write_reg(BMP280_I2C_ADDR, REG_CONFIG, 0x10);
    drv_i2c_write_reg(BMP280_I2C_ADDR, REG_CTRL_MEAS, 0x57);

    delay_ms(50);   // 手册上 x2/x16 转换一次大概 40ms，等它转完
    return BMP280_OK;
}

// 温度补偿，返回 0.01℃，代码是照手册第 22 页抄的
static int32_t compensate_T(int32_t adc_T)
{
    int32_t var1;
    int32_t var2;

    var1 = ((((adc_T >> 3) - ((int32_t)dig_T1 << 1))) * ((int32_t)dig_T2)) >> 11;
    var2 = (((((adc_T >> 4) - ((int32_t)dig_T1)) *
              ((adc_T >> 4) - ((int32_t)dig_T1))) >> 12) * ((int32_t)dig_T3)) >> 14;

    t_fine = var1 + var2;

    return (t_fine * 5 + 128) >> 8;
}

// 气压补偿，返回帕
static uint32_t compensate_P(int32_t adc_P)
{
    int32_t  var1;
    int32_t  var2;
    uint32_t p;

    var1 = (((int32_t)t_fine) >> 1) - (int32_t)64000;
    var2 = (((var1 >> 2) * (var1 >> 2)) >> 11) * ((int32_t)dig_P6);
    var2 = var2 + ((var1 * ((int32_t)dig_P5)) << 1);
    var2 = (var2 >> 2) + (((int32_t)dig_P4) << 16);
    var1 = (((dig_P3 * (((var1 >> 2) * (var1 >> 2)) >> 13)) >> 3) +
            ((((int32_t)dig_P2) * var1) >> 1)) >> 18;
    var1 = ((((32768 + var1)) * ((int32_t)dig_P1)) >> 15);

    if (var1 == 0)
    {
        return 0;
    }

    p = (((uint32_t)(((int32_t)1048576) - adc_P) - (uint32_t)(var2 >> 12))) * 3125;

    // 手册说这里要分两种情况，不然 p*2 会超出 32 位
    if (p < 0x80000000)
    {
        p = (p << 1) / ((uint32_t)var1);
    }
    else
    {
        p = (p / (uint32_t)var1) * 2;
    }

    return p;
}

uint8_t drv_bmp280_read(bmp280_data_t *out)
{
    uint8_t buf[6];
    int32_t adc_P;
    int32_t adc_T;

    if (out == 0)
    {
        return BMP280_ERR_PARAM;
    }

    // 0xF7~0xFC：气压 3 个字节 + 温度 3 个字节，要一次读完
    if (drv_i2c_read_regs(BMP280_I2C_ADDR, REG_PRESS_MSB, buf, 6) != I2C_OK)
    {
        return BMP280_ERR_I2C;
    }

    // 数据是 20 位的，第 3 个字节只有高 4 位有用
    adc_P = ((int32_t)buf[0] << 12) | ((int32_t)buf[1] << 4) | (buf[2] >> 4);
    adc_T = ((int32_t)buf[3] << 12) | ((int32_t)buf[4] << 4) | (buf[5] >> 4);

    // 气压补偿要用温度算出来的 t_fine，所以两个都要算，顺序不能反
    compensate_T(adc_T);
    out->pressure = compensate_P(adc_P);

    return BMP280_OK;
}
