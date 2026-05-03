/**
  ******************************************************************************
  * @file    main.c
  * @brief   智能灌溉系统主程序
  * @version 1.0.0
  * @date    2026-05-03
  ******************************************************************************
  * @description
  * 本程序实现了一个基于STM32的智能灌溉系统，主要功能包括：
  * - ESP8266 WiFi连接（AT指令模式）
  * - MQTT协议连接公共Broker（如test.mosquitto.org）
  * - 土壤湿度传感器数据采集
  * - DHT11温湿度传感器数据采集
  * - 水泵远程控制
  * - 基于阈值的自动灌溉
  * - 定时数据上报
  ******************************************************************************
  */

#include "stm32f10x.h"
#include "stdio.h"
#include "string.h"
#include "esp8266.h"
#include "mqtt.h"
#include "sensor.h"
#include "pump.h"
#include "config.h"

/* 全局变量定义 */
volatile uint32_t sys_tick = 0;           /* 系统滴答计数器（ms） */
volatile uint8_t sensor_read_flag = 0;     /* 传感器读取标志 */
volatile uint8_t mqtt_publish_flag = 0;    /* MQTT发布标志 */
volatile uint8_t connection_check_flag = 0; /* 连接检查标志（每3秒） */
volatile uint8_t pump_check_flag = 0;      /* 水泵检查标志（每100ms） */

/* 全局状态变量定义（config.h中声明为extern） */
DeviceStatus_t g_device_status;            /* 设备状态 */
/* 注意: g_sensor_data 已在 sensor.c 中定义 */

/* STM32F1 96位唯一ID地址 */
#define UNIQUE_ID_BASE      ((uint32_t)0x1FFFF7E8)
#define UNIQUE_ID_0         (*(__IO uint32_t *)(UNIQUE_ID_BASE + 0x00))
#define UNIQUE_ID_1         (*(__IO uint32_t *)(UNIQUE_ID_BASE + 0x04))
#define UNIQUE_ID_2         (*(__IO uint32_t *)(UNIQUE_ID_BASE + 0x08))

/* 函数声明 */
void SystemClock_Config(void);
void GPIO_Config(void);
void USART1_Config(void);
void USART2_Config(void);
void TIM2_Config(void);
void Delay_ms(uint32_t ms);
void Delay_us(uint32_t us);
void Generate_Unique_ClientID(char *buffer, uint8_t max_len);
void Connection_Manager(void);

/**
  * @brief  主函数
  * @param  无
  * @retval int
  */
int main(void)
{
    /* 系统初始化 */
    SystemClock_Config();                    /* 配置系统时钟为72MHz */
    GPIO_Config();                           /* 配置GPIO */
    USART1_Config();                         /* 配置USART1（调试串口，PA9/PA10） */
    USART2_Config();                         /* 配置USART2（ESP8266串口，PA2/PA3） */
    TIM2_Config();                           /* 配置定时器2（用于延时和定时任务） */
    
    /* 使能所有中断 */
    __enable_irq();
    
    /* 初始化全局状态变量 */
    memset(&g_device_status, 0, sizeof(g_device_status));
    memset(&g_sensor_data, 0, sizeof(g_sensor_data));
    
    /* 设置默认传感器值 */
    g_sensor_data.temperature = 25.0f;
    g_sensor_data.humidity = 50.0f;
    g_sensor_data.soil_moisture = 50;
    g_sensor_data.soil_moisture_adc = 2048;
    
    /* 初始化MQTT配置（MQTT_Init会读取config.h默认值） */
    MQTT_Init();
    
    printf("\r\n========================================\r\n");
    printf("   STM32 智能灌溉系统 v1.0.1\r\n");
    printf("========================================\r\n");
    printf("系统初始化完成...\r\n");
    
    /* 初始化各模块 */
    printf("\r\n[1/5] 初始化ESP8266 WiFi模块...\r\n");
    if (ESP8266_Init())
    {
        printf("  -> ESP8266初始化成功！\r\n");
    }
    else
    {
        printf("  -> [错误] ESP8266初始化失败！\r\n");
        while (1)
        {
            LED_BLINK();           /* LED闪烁表示错误 */
            Delay_ms(500);
        }
    }
    
    printf("\r\n[2/5] 连接WiFi网络...\r\n");
    printf("  网络名称: %s\r\n", WIFI_SSID);
    if (ESP8266_ConnectAP(WIFI_SSID, WIFI_PASSWORD) == ESP8266_OK)
    {
        printf("  -> WiFi连接成功！\r\n");
        printf("  -> IP地址: %s\r\n", ESP8266_GetIP());
        g_device_status.wifi_connected = 1;
        
        /* 保存IP地址 */
        strncpy(g_device_status.ip_address, ESP8266_GetIP(), sizeof(g_device_status.ip_address) - 1);
    }
    else
    {
        printf("  -> [警告] WiFi连接失败，但继续运行（后台将自动重连）\r\n");
        g_device_status.wifi_connected = 0;
        /* 不再死机，后台连接管理器会自动尝试重连 */
    }
    
    printf("\r\n[3/5] 连接MQTT Broker...\r\n");
    
    /* 生成基于芯片唯一ID的客户端ID */
    char unique_client_id[32];
    Generate_Unique_ClientID(unique_client_id, sizeof(unique_client_id));
    
    /* 更新设备状态中的设备ID */
    strncpy(g_device_status.device_id, unique_client_id, sizeof(g_device_status.device_id) - 1);
    
    /* 更新MQTT配置中的客户端ID */
    strncpy(g_mqtt_config.client_id, unique_client_id, sizeof(g_mqtt_config.client_id) - 1);
    
    printf("  Broker地址: %s:%d\r\n", MQTT_BROKER, MQTT_PORT);
    printf("  客户端ID: %s\r\n", unique_client_id);
    
    if (MQTT_ConnectWithConfig(&g_mqtt_config))
    {
        printf("  -> MQTT连接成功！\r\n");
    }
    else
    {
        printf("  -> [警告] MQTT连接失败，但继续运行（后台将自动重连）\r\n");
        /* 不再死机，而是让后台连接管理器处理重连 */
    }
    
    printf("\r\n[4/5] 订阅控制主题...\r\n");
    if (MQTT_Subscribe(MQTT_TOPIC_CONTROL))
    {
        printf("  -> 订阅主题成功: %s\r\n", MQTT_TOPIC_CONTROL);
    }
    else
    {
        printf("  -> [警告] 订阅主题失败！\r\n");
    }
    
    printf("\r\n[5/5] 初始化传感器和水泵...\r\n");
    Sensor_Init();                          /* 初始化传感器 */
    Pump_Init();                            /* 初始化水泵控制 */
    printf("  -> 传感器和水泵初始化完成！\r\n");
    
    printf("\r\n========================================\r\n");
    printf("   系统启动完成，进入主循环\r\n");
    printf("========================================\r\n");
    
    /* 主循环 */
    while (1)
    {
        /* 处理MQTT接收数据 */
        MQTT_Process();
        
        /* 水泵超时检查（每100ms）：手动和自动模式都检查 */
        if (pump_check_flag)
        {
            pump_check_flag = 0;
            Pump_CheckTimeout();
        }
        
        /* 连接管理器（每3秒）：独立的后台重连机制 */
        if (connection_check_flag)
        {
            connection_check_flag = 0;
            Connection_Manager();
        }
        
        /* 检查传感器读取标志（每2秒） */
        if (sensor_read_flag)
        {
            sensor_read_flag = 0;
            Read_Sensors();               /* 读取所有传感器数据 */
            
            /* 自动灌溉逻辑 */
            Automatic_Irrigation();
        }
        
        /* 检查MQTT发布标志（每5秒） */
        if (mqtt_publish_flag)
        {
            mqtt_publish_flag = 0;
            /* 只有连接成功才发布数据 */
            if (MQTT_IsConnected())
            {
                Publish_Sensor_Data();    /* 发布传感器数据 */
            }
        }
        
        /* 喂狗（如果启用了独立看门狗） */
#ifdef USE_IWDG
        IWDG_ReloadCounter();
#endif
        
        /* 短暂延时，让CPU休息一下 */
        Delay_ms(10);
    }
}

/**
  * @brief  系统时钟配置
  * @note   配置系统时钟为72MHz，使用外部8MHz晶振
  */
void SystemClock_Config(void)
{
    ErrorStatus HSEStartUpStatus;
    
    /* 使能HSE */
    RCC_HSEConfig(RCC_HSE_ON);
    
    /* 等待HSE就绪 */
    HSEStartUpStatus = RCC_WaitForHSEStartUp();
    
    if (HSEStartUpStatus == SUCCESS)
    {
        /* 使能预取缓冲 */
        FLASH_PrefetchBufferCmd(FLASH_PrefetchBuffer_Enable);
        
        /* 设置Flash等待周期：2个等待周期（72MHz） */
        FLASH_SetLatency(FLASH_Latency_2);
        
        /* 配置AHB、APB1、APB2预分频器 */
        RCC_HCLKConfig(RCC_SYSCLK_Div1);      /* AHB = 72MHz */
        RCC_PCLK1Config(RCC_HCLK_Div2);        /* APB1 = 36MHz */
        RCC_PCLK2Config(RCC_HCLK_Div1);        /* APB2 = 72MHz */
        
        /* 配置PLL：8MHz * 9 = 72MHz */
        RCC_PLLConfig(RCC_PLLSource_HSE_Div1, RCC_PLLMul_9);
        
        /* 使能PLL */
        RCC_PLLCmd(ENABLE);
        
        /* 等待PLL就绪 */
        while (RCC_GetFlagStatus(RCC_FLAG_PLLRDY) == RESET);
        
        /* 选择PLL作为系统时钟源 */
        RCC_SYSCLKConfig(RCC_SYSCLKSource_PLLCLK);
        
        /* 等待PLL被选为系统时钟 */
        while (RCC_GetSYSCLKSource() != 0x08);
    }
    else
    {
        /* HSE启动失败，使用内部HSI */
        while (1);
    }
}

/**
  * @brief  GPIO配置
  * @note   配置LED引脚（PC13）和其他通用GPIO
  */
void GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    
    /* 使能GPIOC时钟 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC | RCC_APB2Periph_AFIO, ENABLE);
    
    /* 配置LED引脚（PC13）为推挽输出 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_13;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOC, &GPIO_InitStructure);
    
    /* 关闭LED（低电平点亮） */
    GPIO_SetBits(GPIOC, GPIO_Pin_13);
}

/**
  * @brief  USART1配置（调试串口）
  * @note   PA9: TX, PA10: RX, 波特率115200
  */
void USART1_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;
    
    /* 使能USART1和GPIOA时钟 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1 | RCC_APB2Periph_GPIOA, ENABLE);
    
    /* 配置PA9（USART1_TX）为复用推挽输出 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);
    
    /* 配置PA10（USART1_RX）为浮空输入 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &GPIO_InitStructure);
    
    /* USART1配置 */
    USART_InitStructure.USART_BaudRate = 115200;
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART1, &USART_InitStructure);
    
    /* 使能USART1接收中断 */
    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    
    /* 配置NVIC */
    NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 3;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 3;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
    
    /* 使能USART1 */
    USART_Cmd(USART1, ENABLE);
}

/**
  * @brief  USART2配置（ESP8266串口）
  * @note   PA2: TX, PA3: RX, 波特率115200
  */
void USART2_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;
    
    /* 使能USART2和GPIOA时钟 */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    
    /* 配置PA2（USART2_TX）为复用推挽输出 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);
    
    /* 配置PA3（USART2_RX）为浮空输入 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_3;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &GPIO_InitStructure);
    
    /* USART2配置 */
    USART_InitStructure.USART_BaudRate = 115200;
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART2, &USART_InitStructure);
    
    /* 使能USART2接收中断 */
    USART_ITConfig(USART2, USART_IT_RXNE, ENABLE);
    
    /* 配置NVIC */
    NVIC_InitStructure.NVIC_IRQChannel = USART2_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 2;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 2;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
    
    /* 使能USART2 */
    USART_Cmd(USART2, ENABLE);
}

/**
  * @brief  定时器2配置
  * @note   用于生成1ms定时中断，实现系统滴答和延时
  */
void TIM2_Config(void)
{
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
    NVIC_InitTypeDef NVIC_InitStructure;
    
    /* 使能TIM2时钟 */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);
    
    /* 配置TIM2：计数频率1kHz（1ms中断一次） */
    /* 预分频值：72MHz / 72 = 1MHz */
    TIM_TimeBaseStructure.TIM_Prescaler = 72 - 1;
    /* 自动重装载值：1MHz / 1000 = 1kHz */
    TIM_TimeBaseStructure.TIM_Period = 1000 - 1;
    TIM_TimeBaseStructure.TIM_ClockDivision = 0;
    TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM2, &TIM_TimeBaseStructure);
    
    /* 使能TIM2更新中断 */
    TIM_ITConfig(TIM2, TIM_IT_Update, ENABLE);
    
    /* 配置NVIC */
    NVIC_InitStructure.NVIC_IRQChannel = TIM2_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
    
    /* 使能TIM2 */
    TIM_Cmd(TIM2, ENABLE);
}

/**
  * @brief  毫秒级延时函数
  * @param  ms: 延时毫秒数
  */
void Delay_ms(uint32_t ms)
{
    uint32_t start_tick = sys_tick;
    while ((sys_tick - start_tick) < ms);
}

/**
  * @brief  微秒级延时函数
  * @param  us: 延时微秒数
  */
void Delay_us(uint32_t us)
{
    uint32_t i;
    for (i = 0; i < (us * 8); i++);
}

/**
  * @brief  TIM2中断服务函数
  * @note   每1ms触发一次，用于系统滴答和定时任务
  */
void TIM2_IRQHandler(void)
{
    static uint16_t sensor_timer = 0;      /* 传感器读取定时器 */
    static uint16_t mqtt_timer = 0;        /* MQTT发布定时器 */
    static uint16_t connection_timer = 0;  /* 连接检查定时器 */
    static uint16_t pump_timer = 0;        /* 水泵检查定时器 */
    
    if (TIM_GetITStatus(TIM2, TIM_IT_Update) != RESET)
    {
        sys_tick++;
        
        /* 水泵超时检查：每100ms */
        pump_timer++;
        if (pump_timer >= 100)
        {
            pump_timer = 0;
            pump_check_flag = 1;
        }
        
        /* 传感器读取：每2000ms（2秒） */
        sensor_timer++;
        if (sensor_timer >= 2000)
        {
            sensor_timer = 0;
            sensor_read_flag = 1;
        }
        
        /* 连接检查：每3000ms（3秒） */
        connection_timer++;
        if (connection_timer >= 3000)
        {
            connection_timer = 0;
            connection_check_flag = 1;
        }
        
        /* MQTT发布：每5000ms（5秒） */
        mqtt_timer++;
        if (mqtt_timer >= 5000)
        {
            mqtt_timer = 0;
            mqtt_publish_flag = 1;
        }
        
        TIM_ClearITPendingBit(TIM2, TIM_IT_Update);
    }
}

/**
  * @brief  USART1中断服务函数（调试串口）
  * @note   接收调试命令
  */
void USART1_IRQHandler(void)
{
    if (USART_GetITStatus(USART1, USART_IT_RXNE) != RESET)
    {
        uint8_t ch = USART_ReceiveData(USART1);
        /* 可以在这里添加调试命令处理 */
        USART_SendData(USART1, ch);  /* 回显 */
        USART_ClearITPendingBit(USART1, USART_IT_RXNE);
    }
}

/**
  * @brief  重定向printf函数到USART1
  */
int fputc(int ch, FILE *f)
{
    USART_SendData(USART1, (uint8_t)ch);
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);
    return ch;
}

/* 以下函数在其他模块中实现 */

/**
  * @brief  读取传感器数据
  */
void Read_Sensors(void) __attribute__((weak));
void Read_Sensors(void)
{
    /* 弱函数，实际实现在sensor.c中 */
}

/**
  * @brief  自动灌溉逻辑
  */
void Automatic_Irrigation(void) __attribute__((weak));
void Automatic_Irrigation(void)
{
    /* 弱函数，实际实现在pump.c中 */
}

/**
  * @brief  发布传感器数据到MQTT
  */
void Publish_Sensor_Data(void) __attribute__((weak));
void Publish_Sensor_Data(void)
{
    /* 弱函数，实际实现在mqtt.c中 */
}

/**
  * @brief  生成基于芯片唯一ID的客户端ID
  * @param  buffer: 输出缓冲区
  * @param  max_len: 缓冲区最大长度
  * @note   STM32F1的96位唯一ID分为3个32位寄存器
  *         生成格式: Irrigation_XXXXXX (XXXXXX为ID的后6位十六进制)
  */
void Generate_Unique_ClientID(char *buffer, uint8_t max_len)
{
    uint32_t id0, id1, id2;
    uint32_t short_id;
    
    if (buffer == NULL || max_len < 16)
    {
        return;
    }
    
    /* 读取96位唯一ID */
    id0 = UNIQUE_ID_0;
    id1 = UNIQUE_ID_1;
    id2 = UNIQUE_ID_2;
    
    /* 取部分位做短ID（避免太长）：
     * 异或所有ID，取低24位生成6位十六进制字符
     */
    short_id = (id0 ^ id1 ^ id2) & 0x00FFFFFF;
    
    /* 生成客户端ID: Irrigation_XXXXXX */
    snprintf(buffer, max_len, "Irrigation_%06lX", (unsigned long)short_id);
    
    printf("\r\n[系统] 芯片唯一ID生成客户端ID: %s\r\n", buffer);
    printf("  -> 完整ID: %08lX-%08lX-%08lX\r\n", 
           (unsigned long)id0, (unsigned long)id1, (unsigned long)id2);
}

/**
  * @brief  连接管理器（独立后台重连机制）
  * @note   每3秒调用一次，处理WiFi和MQTT的断线重连
  *         连接优先级：先连WiFi，WiFi连上后再连MQTT
  */
void Connection_Manager(void)
{
    static uint8_t reconnect_attempts = 0;      /* 连续重连尝试次数 */
    static uint32_t last_connect_time = 0;      /* 上次连接尝试时间 */
    
    /* ========== 第一阶段：检查WiFi连接 ========== */
    if (!ESP8266_IsConnected())
    {
        /* WiFi已断开 */
        if (g_device_status.wifi_connected)
        {
            /* 刚刚断开 */
            printf("\r\n[连接管理] WiFi已断开！\r\n");
            g_device_status.wifi_connected = 0;
            g_esp8266_wifi_connected = 0;
            
            /* WiFi断开时，MQTT也必然断开 */
            if (g_mqtt_connected)
            {
                MQTT_Disconnect();
                g_mqtt_connected = 0;
                g_device_status.mqtt_connected = 0;
            }
            
            reconnect_attempts = 0;
        }
        
        /* 重连WiFi：有冷却时间，避免过于频繁尝试 */
        uint32_t now = sys_tick;
        
        /* 重试间隔策略：
         * 前3次：每3秒尝试一次
         * 3次后：每10秒尝试一次
         * 10次后：每30秒尝试一次
         */
        uint32_t retry_interval;
        if (reconnect_attempts < 3)
            retry_interval = 3000;
        else if (reconnect_attempts < 10)
            retry_interval = 10000;
        else
            retry_interval = 30000;
        
        if ((now - last_connect_time) >= retry_interval)
        {
            last_connect_time = now;
            reconnect_attempts++;
            
            printf("\r\n[连接管理] 尝试WiFi重连 (第%d次)...\r\n", reconnect_attempts);
            printf("  -> 间隔: %ds\r\n", retry_interval / 1000);
            
            if (ESP8266_ConnectAP(WIFI_SSID, WIFI_PASSWORD) == ESP8266_OK)
            {
                /* WiFi重连成功 */
                printf("  -> WiFi重连成功！IP: %s\r\n", ESP8266_GetIP());
                g_device_status.wifi_connected = 1;
                g_esp8266_wifi_connected = 1;
                
                /* 更新IP地址到设备状态 */
                strncpy(g_device_status.ip_address, ESP8266_GetIP(), sizeof(g_device_status.ip_address) - 1);
                
                /* 重置重连计数 */
                reconnect_attempts = 0;
            }
            else
            {
                printf("  -> WiFi重连失败\r\n");
            }
        }
        
        /* WiFi没连上，不需要尝试MQTT */
        return;
    }
    else
    {
        /* WiFi已连接，确保状态标志正确 */
        if (!g_device_status.wifi_connected)
        {
            g_device_status.wifi_connected = 1;
        }
    }
    
    /* ========== 第二阶段：检查MQTT连接（WiFi已连接时） ========== */
    if (!MQTT_IsConnected())
    {
        /* MQTT已断开 */
        if (g_device_status.mqtt_connected)
        {
            /* 刚刚断开 */
            printf("\r\n[连接管理] MQTT已断开！\r\n");
            g_device_status.mqtt_connected = 0;
            g_mqtt_connected = 0;
        }
        
        /* 尝试重连MQTT */
        static uint8_t mqtt_reconnect_attempts = 0;
        static uint32_t last_mqtt_connect_time = 0;
        
        uint32_t now = sys_tick;
        
        /* MQTT重连间隔：每5秒尝试一次 */
        if ((now - last_mqtt_connect_time) >= 5000)
        {
            last_mqtt_connect_time = now;
            mqtt_reconnect_attempts++;
            
            printf("\r\n[连接管理] 尝试MQTT重连 (第%d次)...\r\n", mqtt_reconnect_attempts);
            
            if (MQTT_Connect() == MQTT_OK)
            {
                printf("  -> MQTT重连成功！\r\n");
                g_mqtt_connected = 1;
                g_device_status.mqtt_connected = 1;
                
                /* 重新订阅控制主题 */
                printf("  -> 重新订阅控制主题...\r\n");
                if (MQTT_Subscribe(MQTT_TOPIC_CONTROL) == MQTT_OK)
                {
                    printf("  -> 订阅成功！\r\n");
                }
                
                /* 重置重连计数 */
                mqtt_reconnect_attempts = 0;
            }
            else
            {
                printf("  -> MQTT重连失败\r\n");
            }
        }
    }
    else
    {
        /* MQTT已连接，确保状态标志正确 */
        if (!g_device_status.mqtt_connected)
        {
            g_device_status.mqtt_connected = 1;
        }
    }
}
