/**
  ******************************************************************************
  * @file    sensor.c
  * @brief   传感器驱动实现
  * @version 1.0.0
  ******************************************************************************
  * @description
  * 本文件实现了以下传感器的驱动：
  * 1. 土壤湿度传感器：通过ADC读取模拟电压，转换为湿度百分比
  * 2. DHT11温湿度传感器：单总线协议，读取温度和湿度
  ******************************************************************************
  */

#include "sensor.h"
#include <string.h>
#include <stdio.h>

/* ============================================
   全局变量定义
   ============================================ */

SensorData_t g_sensor_data;                  /* 全局传感器数据 */

/* ============================================
   函数实现
   ============================================ */

/**
  * @brief  传感器模块初始化
  */
void Sensor_Init(void)
{
    /* 初始化传感器数据结构 */
    memset(&g_sensor_data, 0, sizeof(g_sensor_data));
    g_sensor_data.temperature = 25.0f;
    g_sensor_data.humidity = 50.0f;
    g_sensor_data.soil_moisture = 50;
    g_sensor_data.soil_moisture_adc = 2048;
    
    /* 初始化ADC（土壤湿度传感器） */
    printf("  -> 初始化ADC（土壤湿度传感器）...\r\n");
    ADC_SoilMoisture_Init();
    
    /* 初始化DHT11 */
    printf("  -> 初始化DHT11温湿度传感器...\r\n");
    DHT11_Init();
}

/**
  * @brief  读取所有传感器数据
  */
void Read_Sensors(void)
{
    uint16_t adc_value;
    uint8_t moisture;
    float temperature, humidity;
    Sensor_StatusTypeDef dht_status;
    
    /* 读取土壤湿度（取5次平均值） */
    adc_value = ADC_SoilMoisture_ReadAverage(5);
    moisture = ADC_SoilMoisture_ReadPercent(adc_value);
    
    /* 更新全局数据 */
    g_sensor_data.soil_moisture_adc = adc_value;
    g_sensor_data.soil_moisture = moisture;
    
    /* 读取DHT11温湿度 */
    dht_status = DHT11_Read(&temperature, &humidity);
    
    if (dht_status == SENSOR_OK)
    {
        g_sensor_data.temperature = temperature;
        g_sensor_data.humidity = humidity;
    }
    
    /* 更新时间戳 */
    g_sensor_data.timestamp = sys_tick;
    
    /* 调试输出 */
    printf("\r\n[传感器数据]\r\n");
    printf("  温度: %.1f°C\r\n", g_sensor_data.temperature);
    printf("  湿度: %.1f%%\r\n", g_sensor_data.humidity);
    printf("  土壤湿度: %d%% (ADC: %d)\r\n", g_sensor_data.soil_moisture, g_sensor_data.soil_moisture_adc);
}

/* ============================================
   土壤湿度传感器（ADC）函数实现
   ============================================ */

/**
  * @brief  ADC初始化
  */
void ADC_SoilMoisture_Init(void)
{
    ADC_InitTypeDef ADC_InitStructure;
    GPIO_InitTypeDef GPIO_InitStructure;
    
    /* 使能GPIOA和ADC1时钟 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_ADC1, ENABLE);
    
    /* 配置PA0为模拟输入 */
    GPIO_InitStructure.GPIO_Pin = SOIL_MOISTURE_ADC_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AIN;
    GPIO_Init(SOIL_MOISTURE_ADC_PORT, &GPIO_InitStructure);
    
    /* ADC1配置 */
    ADC_DeInit(ADC1);
    
    ADC_InitStructure.ADC_Mode = ADC_Mode_Independent;          /* 独立模式 */
    ADC_InitStructure.ADC_ScanConvMode = DISABLE;                /* 单通道模式 */
    ADC_InitStructure.ADC_ContinuousConvMode = DISABLE;          /* 单次转换模式 */
    ADC_InitStructure.ADC_ExternalTrigConv = ADC_ExternalTrigConv_None;  /* 软件触发 */
    ADC_InitStructure.ADC_DataAlign = ADC_DataAlign_Right;       /* 右对齐 */
    ADC_InitStructure.ADC_NbrOfChannel = 1;                       /* 转换通道数量 */
    ADC_Init(ADC1, &ADC_InitStructure);
    
    /* 使能ADC1 */
    ADC_Cmd(ADC1, ENABLE);
    
    /* ADC校准 */
    ADC_ResetCalibration(ADC1);
    while (ADC_GetResetCalibrationStatus(ADC1));
    
    ADC_StartCalibration(ADC1);
    while (ADC_GetCalibrationStatus(ADC1));
}

/**
  * @brief  读取土壤湿度ADC原始值
  */
uint16_t ADC_SoilMoisture_ReadRaw(void)
{
    /* 配置常规通道 */
    ADC_RegularChannelConfig(ADC1, SOIL_MOISTURE_ADC_CHANNEL, 1, ADC_SampleTime_55Cycles5);
    
    /* 开始软件转换 */
    ADC_SoftwareStartConvCmd(ADC1, ENABLE);
    
    /* 等待转换完成 */
    while (ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC) == RESET);
    
    /* 读取转换结果 */
    return ADC_GetConversionValue(ADC1);
}

/**
  * @brief  读取土壤湿度百分比
  */
uint8_t ADC_SoilMoisture_ReadPercent(uint16_t raw_value)
{
    int32_t dry_value = SOIL_MOISTURE_DRY_VALUE;    /* 干燥时的ADC值（高） */
    int32_t wet_value = SOIL_MOISTURE_WET_VALUE;     /* 湿润时的ADC值（低） */
    int32_t range;
    int32_t value;
    int32_t percent;
    
    /* 限制原始值范围 */
    if (raw_value > dry_value) raw_value = dry_value;
    if (raw_value < wet_value) raw_value = wet_value;
    
    /* 计算范围 */
    range = dry_value - wet_value;
    if (range <= 0)
    {
        return 0;
    }
    
    /* 转换为湿度百分比
     * 干燥时：ADC值接近dry_value → 湿度0%
     * 湿润时：ADC值接近wet_value → 湿度100%
     */
    value = dry_value - raw_value;  /* 干燥部分 */
    percent = (value * 100) / range;
    
    /* 限制范围0-100 */
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    
    return (uint8_t)percent;
}

/**
  * @brief  多次读取并取平均值
  */
uint16_t ADC_SoilMoisture_ReadAverage(uint8_t times)
{
    uint32_t sum = 0;
    uint8_t i;
    uint16_t value;
    
    if (times == 0) times = 1;
    
    for (i = 0; i < times; i++)
    {
        value = ADC_SoilMoisture_ReadRaw();
        sum += value;
        Delay_ms(10);
    }
    
    return (uint16_t)(sum / times);
}

/* ============================================
   DHT11温湿度传感器函数实现
   ============================================ */

/**
  * @brief  DHT11初始化
  */
void DHT11_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    
    /* 使能GPIOA时钟 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    
    /* 配置为输入模式（初始状态） */
    GPIO_InitStructure.GPIO_Pin = DHT11_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(DHT11_PORT, &GPIO_InitStructure);
}

/**
  * @brief  复位DHT11总线
  */
static Sensor_StatusTypeDef DHT11_Reset(void)
{
    /* 配置为输出 */
    DHT11_GPIO_OUTPUT();
    
    /* 拉低总线至少18ms */
    DHT11_LOW();
    Delay_ms(20);  /* 20ms > 18ms */
    
    /* 拉高总线，等待20-40us */
    DHT11_HIGH();
    Delay_us(30);
    
    /* 配置为输入，等待响应 */
    DHT11_GPIO_INPUT();
    
    /* 等待DHT11拉低响应（响应信号） */
    return DHT11_WaitResponse();
}

/**
  * @brief  等待DHT11的响应信号
  */
static Sensor_StatusTypeDef DHT11_WaitResponse(void)
{
    uint32_t timeout = 0;
    
    /* 等待低电平（DHT11拉低80us） */
    while (DHT11_READ() == 1)
    {
        timeout++;
        Delay_us(1);
        if (timeout > 100)  /* 超时100us */
        {
            return SENSOR_TIMEOUT;
        }
    }
    
    timeout = 0;
    
    /* 等待高电平（DHT11拉高80us） */
    while (DHT11_READ() == 0)
    {
        timeout++;
        Delay_us(1);
        if (timeout > 100)
        {
            return SENSOR_TIMEOUT;
        }
    }
    
    timeout = 0;
    
    /* 等待数据开始（拉低50us） */
    while (DHT11_READ() == 1)
    {
        timeout++;
        Delay_us(1);
        if (timeout > 100)
        {
            return SENSOR_TIMEOUT;
        }
    }
    
    return SENSOR_OK;
}

/**
  * @brief  读取一位数据
  * @note   DHT11数据位格式：
  *         - 0: 50us低电平 + 26-28us高电平
  *         - 1: 50us低电平 + 70us高电平
  */
static uint8_t DHT11_ReadBit(void)
{
    uint32_t timeout = 0;
    
    /* 等待低电平结束（每一位开始都是50us低电平） */
    while (DHT11_READ() == 0)
    {
        timeout++;
        Delay_us(1);
        if (timeout > 100)
        {
            return 0;
        }
    }
    
    /* 开始计时高电平持续时间 */
    timeout = 0;
    while (DHT11_READ() == 1)
    {
        timeout++;
        Delay_us(1);
        if (timeout > 100)
        {
            break;
        }
    }
    
    /* 根据高电平持续时间判断是0还是1
     * - 26-28us: 0
     * - 70us: 1
     * 这里timeout计数，大致判断
     */
    if (timeout > 40)  /* 高电平时间较长，认为是1 */
    {
        return 1;
    }
    else
    {
        return 0;
    }
}

/**
  * @brief  读取一个字节
  */
static uint8_t DHT11_ReadByte(void)
{
    uint8_t i;
    uint8_t byte = 0;
    
    for (i = 0; i < 8; i++)
    {
        byte <<= 1;
        byte |= DHT11_ReadBit();
    }
    
    return byte;
}

/**
  * @brief  读取DHT11原始数据
  */
Sensor_StatusTypeDef DHT11_ReadRaw(DHT11_Data_t *data)
{
    Sensor_StatusTypeDef status;
    uint8_t checksum_calc;
    
    if (data == NULL)
    {
        return SENSOR_ERROR;
    }
    
    /* 复位总线 */
    status = DHT11_Reset();
    if (status != SENSOR_OK)
    {
        return status;
    }
    
    /* 读取40位数据（5字节） */
    data->humidity_int = DHT11_ReadByte();
    data->humidity_dec = DHT11_ReadByte();
    data->temp_int = DHT11_ReadByte();
    data->temp_dec = DHT11_ReadByte();
    data->checksum = DHT11_ReadByte();
    
    /* 校验和验证：校验和 = 湿度整数 + 湿度小数 + 温度整数 + 温度小数 */
    checksum_calc = data->humidity_int + data->humidity_dec + 
                    data->temp_int + data->temp_dec;
    
    if (checksum_calc != data->checksum)
    {
        return SENSOR_CHECKSUM_ERROR;
    }
    
    return SENSOR_OK;
}

/**
  * @brief  读取DHT11温湿度值（浮点格式）
  */
Sensor_StatusTypeDef DHT11_Read(float *temperature, float *humidity)
{
    DHT11_Data_t data;
    Sensor_StatusTypeDef status;
    uint8_t retry = 3;  /* 最多重试3次 */
    
    if (temperature == NULL || humidity == NULL)
    {
        return SENSOR_ERROR;
    }
    
    /* DHT11读取间隔至少2秒 */
    static uint32_t last_read_time = 0;
    if ((sys_tick - last_read_time) < 2000)
    {
        /* 读取太频繁，直接返回上次值（简化处理） */
        return SENSOR_OK;
    }
    
    while (retry > 0)
    {
        status = DHT11_ReadRaw(&data);
        
        if (status == SENSOR_OK)
        {
            /* 转换为浮点数 */
            *humidity = (float)data.humidity_int + (float)data.humidity_dec * 0.1f;
            
            /* 温度：DHT11的小数部分在0-9之间
             * 注意：如果温度为负数，小数部分最高位为1（简化处理，假设正数）
             */
            *temperature = (float)data.temp_int + (float)data.temp_dec * 0.1f;
            
            last_read_time = sys_tick;
            return SENSOR_OK;
        }
        else if (status == SENSOR_CHECKSUM_ERROR)
        {
            /* 校验和错误，重试 */
            retry--;
            Delay_ms(100);
        }
        else
        {
            /* 其他错误，直接返回 */
            return status;
        }
    }
    
    return SENSOR_CHECKSUM_ERROR;
}

/* ============================================
   延时函数
   ============================================ */

/**
  * @brief  微秒级延时
  * @note   基于72MHz系统时钟，大致的延时
  *         72MHz时，一个循环大约需要12个时钟周期
  *         1us ≈ 72个时钟周期 ≈ 6个循环
  */
void Delay_us(uint32_t us)
{
    uint32_t i, j;
    
    for (i = 0; i < us; i++)
    {
        for (j = 0; j < 8; j++);  /* 约1us（根据实际调整） */
    }
}

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
