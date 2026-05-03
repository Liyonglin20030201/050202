/**
  ******************************************************************************
  * @file    sensor.h
  * @brief   传感器驱动头文件
  * @version 1.0.0
  ******************************************************************************
  * @description
  * 本文件定义了传感器相关的数据结构和函数声明，包括：
  * - 土壤湿度传感器（模拟信号，ADC读取）
  * - DHT11温湿度传感器（单总线协议）
  ******************************************************************************
  */

#ifndef __SENSOR_H
#define __SENSOR_H

#ifdef __cplusplus
 extern "C" {
#endif

#include "stm32f10x.h"
#include "config.h"

/* ============================================
   传感器状态码定义
   ============================================ */
typedef enum
{
    SENSOR_OK = 0,                /* 读取成功 */
    SENSOR_ERROR = 1,             /* 读取失败 */
    SENSOR_TIMEOUT = 2,           /* 超时 */
    SENSOR_CHECKSUM_ERROR = 3,    /* 校验和错误 */
    SENSOR_BUSY = 4               /* 传感器忙 */
} Sensor_StatusTypeDef;

/* ============================================
   DHT11数据结构
   ============================================ */
typedef struct
{
    uint8_t humidity_int;          /* 湿度整数部分 */
    uint8_t humidity_dec;          /* 湿度小数部分（DHT11通常为0） */
    uint8_t temp_int;              /* 温度整数部分 */
    uint8_t temp_dec;              /* 温度小数部分 */
    uint8_t checksum;              /* 校验和 */
} DHT11_Data_t;

/* ============================================
   函数声明
   ============================================ */

/**
  * @brief  传感器模块初始化
  * @note   初始化ADC（土壤湿度传感器）和GPIO（DHT11）
  */
void Sensor_Init(void);

/**
  * @brief  读取所有传感器数据
  * @note   读取土壤湿度和温湿度，并更新全局变量g_sensor_data
  */
void Read_Sensors(void);

/* ============================================
   土壤湿度传感器函数
   ============================================ */

/**
  * @brief  ADC初始化（用于土壤湿度传感器）
  */
void ADC_SoilMoisture_Init(void);

/**
  * @brief  读取土壤湿度ADC原始值
  * @return ADC转换值（0-4095）
  */
uint16_t ADC_SoilMoisture_ReadRaw(void);

/**
  * @brief  读取土壤湿度百分比
  * @param  raw_value: ADC原始值
  * @return 湿度百分比（0-100%）
  * @note   根据校准值转换：
  *         - 干燥空气中：ADC值高 → 湿度低
  *         - 水中：ADC值低 → 湿度高
  */
uint8_t ADC_SoilMoisture_ReadPercent(uint16_t raw_value);

/**
  * @brief  多次读取并取平均值
  * @param  times: 读取次数
  * @return 平均ADC值
  */
uint16_t ADC_SoilMoisture_ReadAverage(uint8_t times);

/* ============================================
   DHT11温湿度传感器函数
   ============================================ */

/**
  * @brief  DHT11传感器初始化
  */
void DHT11_Init(void);

/**
  * @brief  读取DHT11原始数据
  * @param  data: 存储数据的结构体指针
  * @return SENSOR_OK: 成功, 其他: 失败
  */
Sensor_StatusTypeDef DHT11_ReadRaw(DHT11_Data_t *data);

/**
  * @brief  读取DHT11温湿度值（浮点格式）
  * @param  temperature: 存储温度的指针（输出）
  * @param  humidity: 存储湿度的指针（输出）
  * @return SENSOR_OK: 成功, 其他: 失败
  */
Sensor_StatusTypeDef DHT11_Read(float *temperature, float *humidity);

/**
  * @brief  复位DHT11总线
  * @return SENSOR_OK: 传感器响应, 其他: 无响应
  */
static Sensor_StatusTypeDef DHT11_Reset(void);

/**
  * @brief  等待DHT11的响应信号
  * @return SENSOR_OK: 收到响应, 其他: 超时
  */
static Sensor_StatusTypeDef DHT11_WaitResponse(void);

/**
  * @brief  读取一个字节
  * @return 读取到的字节
  */
static uint8_t DHT11_ReadByte(void);

/**
  * @brief  读取一位数据
  * @return 1: 高电平, 0: 低电平
  */
static uint8_t DHT11_ReadBit(void);

/* ============================================
   GPIO操作宏定义（用于DHT11）
   ============================================ */

/* DHT11引脚配置为输出模式 */
#define DHT11_GPIO_OUTPUT() \
    do { \
        GPIO_InitTypeDef GPIO_InitStructure; \
        GPIO_InitStructure.GPIO_Pin = DHT11_PIN; \
        GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP; \
        GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz; \
        GPIO_Init(DHT11_PORT, &GPIO_InitStructure); \
    } while(0)

/* DHT11引脚配置为输入模式 */
#define DHT11_GPIO_INPUT() \
    do { \
        GPIO_InitTypeDef GPIO_InitStructure; \
        GPIO_InitStructure.GPIO_Pin = DHT11_PIN; \
        GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING; \
        GPIO_Init(DHT11_PORT, &GPIO_InitStructure); \
    } while(0)

/* DHT11引脚电平控制 */
#define DHT11_HIGH()      GPIO_SetBits(DHT11_PORT, DHT11_PIN)
#define DHT11_LOW()       GPIO_ResetBits(DHT11_PORT, DHT11_PIN)
#define DHT11_READ()      GPIO_ReadInputDataBit(DHT11_PORT, DHT11_PIN)

/* ============================================
   微秒级延时函数声明
   ============================================ */

/**
  * @brief  微秒级延时（用于DHT11时序）
  * @param  us: 延时微秒数
  * @note   基于系统时钟72MHz，大致的延时
  */
void Delay_us(uint32_t us);

/* ============================================
   外部变量声明
   ============================================ */

extern SensorData_t g_sensor_data;           /* 全局传感器数据 */
extern volatile uint32_t sys_tick;            /* 系统滴答计数器 */

#ifdef __cplusplus
}
#endif

#endif /* __SENSOR_H */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
