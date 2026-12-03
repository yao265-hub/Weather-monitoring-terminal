#include "app_main.h"
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "drv_delay.h"
#include "drv_usart.h"
#include "drv_dht22.h"
#include "drv_i2c_soft.h"
#include "drv_bmp280.h"
#include "drv_oled.h"
// 任务优先级
#define LED_PRIO     1
#define DHT_PRIO     3
#define BMP_PRIO     2
#define OLED_PRIO    1
// 任务栈大小（单位：字）
#define LED_STACK    128
#define DHT_STACK    256
#define BMP_STACK    256
#define OLED_STACK   256
// 采集到的数据，几个任务共用
typedef struct
{
    int16_t  temp;      // 温度，单位 0.1 度（来自 DHT22）
    uint16_t humi;      // 湿度，单位 0.1 %
    uint32_t press;     // 气压，单位 Pa（来自 BMP280）
} sensor_t;

static volatile sensor_t g_sensor;

static void led_task(void *arg);
static void dht_task(void *arg);
static void bmp_task(void *arg);
static void oled_task(void *arg);

void app_led_init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE);

    gpio.GPIO_Pin   = GPIO_Pin_13;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_Init(GPIOC, &gpio);

    GPIO_SetBits(GPIOC, GPIO_Pin_13);
}

// LED 闪烁，看程序有没有在跑
static void led_task(void *arg)
{
    (void)arg;

    while (1)
    {
        GPIOC->ODR ^= GPIO_Pin_13;
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

// 读 DHT22 温湿度，2 秒一次
static void dht_task(void *arg)
{
    dht22_data_t d;

    (void)arg;

    vTaskDelay(pdMS_TO_TICKS(500));

    while (1)
    {
        // 读的时候不能被打断，不然时序会乱
        taskENTER_CRITICAL();
        drv_dht22_read(&d);
        taskEXIT_CRITICAL();

        g_sensor.temp = d.temperature;
        g_sensor.humi = d.humidity;

        if (d.temperature < 0)
        {
            printf("temp=-%d.%d humi=%d.%d\r\n",
                   -d.temperature / 10, -d.temperature % 10,
                   d.humidity / 10, d.humidity % 10);
        }
        else
        {
            printf("temp=%d.%d humi=%d.%d\r\n",
                   d.temperature / 10, d.temperature % 10,
                   d.humidity / 10, d.humidity % 10);
        }

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

// 读 BMP280 气压，1 秒一次
static void bmp_task(void *arg)
{
    bmp280_data_t d;

    (void)arg;

    while (1)
    {
        drv_bmp280_read(&d);

        g_sensor.press = d.pressure;

        printf("press=%d.%02d hPa\r\n",
               (int)(d.pressure / 100), (int)(d.pressure % 100));

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

// 刷新屏幕，500ms 一次
static void oled_task(void *arg)
{
    char buf[20];
    int16_t t;

    (void)arg;

    while (1)
    {
        drv_oled_clear();

        drv_oled_str(0, 0, "Weather Station");

        t = g_sensor.temp;
        if (t < 0)
        {
            sprintf(buf, "T:-%d.%dC H:%d.%d%%", -t / 10, -t % 10,
                    g_sensor.humi / 10, g_sensor.humi % 10);
        }
        else
        {
            sprintf(buf, "T:%d.%dC H:%d.%d%%", t / 10, t % 10,
                    g_sensor.humi / 10, g_sensor.humi % 10);
        }
        drv_oled_str(2, 0, buf);

        sprintf(buf, "P:%d.%02d hPa",
                (int)(g_sensor.press / 100), (int)(g_sensor.press % 100));
        drv_oled_str(4, 0, buf);

        drv_oled_str(6, 0, "DHT22 + BMP280");

        drv_oled_refresh();

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

void app_main_create_tasks(void)
{
    xTaskCreate(led_task,  "led",  LED_STACK,  NULL, LED_PRIO,  NULL);
    xTaskCreate(dht_task,  "dht",  DHT_STACK,  NULL, DHT_PRIO,  NULL);
    xTaskCreate(bmp_task,  "bmp",  BMP_STACK,  NULL, BMP_PRIO,  NULL);
    xTaskCreate(oled_task, "oled", OLED_STACK, NULL, OLED_PRIO, NULL);
}

// 栈溢出进这里
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    while (1)
    {
    }
}

void vApplicationMallocFailedHook(void)
{
    while (1)
    {
    }
}

void vApplicationIdleHook(void)
{
}
