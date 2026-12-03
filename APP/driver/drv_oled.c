#include "drv_oled.h"
#include "drv_i2c_soft.h"
#include "drv_oled_font.h"

// 显存：8 页 x 128 列，每个字节管纵向 8 个像素（bit0 在最上面）
static uint8_t gram[OLED_PAGES][OLED_WIDTH];

// SSD1306 的控制字节：0x00 后面跟的是命令，0x40 后面跟的是显存数据
#define OLED_CTRL_CMD   0x00
#define OLED_CTRL_DATA  0x40

static void oled_cmd(uint8_t c)
{
    drv_i2c_write_ctrl_buf(OLED_I2C_ADDR, OLED_CTRL_CMD, &c, 1);
}

void drv_oled_init(void)
{
    // 128x64 的标准初始化序列，从上电到点亮一共 26 条命令
    // 其中 0x8D,0x14 是开电荷泵，漏了屏幕完全不亮
    static const uint8_t seq[] =
    {
        0xAE,           // 关显示
        0xD5, 0x80,     // 时钟分频
        0xA8, 0x3F,     // 多路复用 64 行
        0xD3, 0x00,     // 显示偏移 0
        0x40,           // 起始行 0
        0x8D, 0x14,     // 开电荷泵
        0x20, 0x00,     // 水平寻址模式
        0xA1,           // 段重映射，左右不反
        0xC8,           // COM 反向扫描，上下不反
        0xDA, 0x12,     // COM 引脚配置
        0x81, 0xCF,     // 对比度
        0xD9, 0xF1,     // 预充电周期
        0xDB, 0x40,     // VCOMH
        0xA4,           // 输出跟随显存
        0xA6,           // 正常显示，不反色
        0xAF            // 开显示
    };
    uint8_t i;

    for (i = 0; i < (uint8_t)sizeof(seq); i++)
    {
        oled_cmd(seq[i]);
    }

    drv_oled_clear();
    drv_oled_refresh();
}

// 清显存。只清内存，要看到黑屏还得再刷新一次
void drv_oled_clear(void)
{
    uint8_t page;
    uint8_t x;

    for (page = 0; page < OLED_PAGES; page++)
    {
        for (x = 0; x < OLED_WIDTH; x++)
        {
            gram[page][x] = 0;
        }
    }
}

void drv_oled_pixel(uint8_t x, uint8_t y, uint8_t on)
{
    if ((x >= OLED_WIDTH) || (y >= 64))
    {
        return;
    }

    // 页号 = y / 8，页内第几位 = y % 8
    // 置位用 |= 是为了不碰这一页的其他像素，清位用 &= ~
    if (on != 0)
    {
        gram[y >> 3][x] |= (uint8_t)(1 << (y & 7));
    }
    else
    {
        gram[y >> 3][x] &= (uint8_t)~(1 << (y & 7));
    }
}

// 写一个 8x16 字符：宽 8 像素，高 16 像素，所以要占 page 和 page+1 两页
// 字库里每个字符 16 字节，前 8 字节是上半部分，后 8 字节是下半部分
void drv_oled_char(uint8_t page, uint8_t x, char c)
{
    const uint8_t *p;
    uint8_t i;

    if ((page > (OLED_PAGES - 2)) || (x > (OLED_WIDTH - 8)))
    {
        return;
    }

    if ((c < 0x20) || (c > 0x7E))
    {
        c = ' ';
    }

    // 字库从空格 0x20 开始，每个字符占 16 个字节
    p = &F8X16[((uint8_t)c - 0x20) * 16];

    // 第 i 列的上半段写进 page，下半段写进 page+1
    for (i = 0; i < 8; i++)
    {
        gram[page][x + i]        = p[i];
        gram[page + 1][x + i]    = p[8 + i];
    }
}

// 写字符串，每个字符占 8 列，超出一行就停
void drv_oled_str(uint8_t page, uint8_t x, const char *s)
{
    while ((*s != '\0') && (x <= (OLED_WIDTH - 8)))
    {
        drv_oled_char(page, x, *s);
        x = (uint8_t)(x + 8);
        s++;
    }
}

void drv_oled_refresh(void)
{
    uint8_t page;

    for (page = 0; page < OLED_PAGES; page++)
    {
        // 刷新一页之前要先把写指针移到这一页的起点，三条命令缺一不可
        oled_cmd((uint8_t)(0xB0 | page));    // 第几页
        oled_cmd(0x00);                      // 列地址低 4 位
        oled_cmd(0x10);                      // 列地址高 4 位

        // 一页 128 字节要在同一个 I2C 事务里发完
        drv_i2c_write_ctrl_buf(OLED_I2C_ADDR, OLED_CTRL_DATA,
                               &gram[page][0], OLED_WIDTH);
    }
}
