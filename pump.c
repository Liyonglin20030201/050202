/**
  ******************************************************************************
  * @file    pump.c
  * @brief   水泵控制和自动灌溉实现
  * @version 1.0.0
  ******************************************************************************
  * @description
  * 本文件实现了水泵控制和自动灌溉逻辑，包括：
  * - GPIO控制水泵开关
  * - 基于土壤湿度的自动灌溉
  * - 保护机制（最长浇水时间、最短启动间隔）
  ******************************************************************************
  */

#include "pump.h"
#include <stdio.h>

/* ============================================
   全局变量定义
   ============================================ */

/* 自动灌溉配置 */
static uint8_t auto_threshold = AUTO_IRRIGATION_THRESHOLD;    /* 启动阈值 */
static uint8_t auto_target = AUTO_IRRIGATION_TARGET;            /* 目标湿度 */
static uint8_t auto_enabled = ENABLE_AUTO_IRRIGATION;           /* 自动模式启用标志 */
static uint8_t auto_state = AUTO_IRRIGATION_IDLE;               /* 自动灌溉状态 */

/* 水泵状态 */
static uint32_t last_watering_end = 0;      /* 上次浇水结束时间 */
static uint32_t current_watering_start = 0; /* 当前浇水开始时间 */
static uint8_t pump_status = 0;              /* 水泵当前状态 */

/* 事件回调 */
static IrrigationCallback_t irrigation_callback = NULL;

/* ============================================
   私有函数声明
   ============================================ */
static void Pump_GPIO_Init(void);
static void NotifyEvent(uint8_t event, uint8_t status);

/* ============================================
   函数实现
   ============================================ */

/**
  * @brief  通知灌溉事件
  */
static void NotifyEvent(uint8_t event, uint8_t status)
{
    if (irrigation_callback != NULL)
    {
        irrigation_callback(event, status);
    }
}

/**
  * @brief  水泵GPIO初始化
  */
static void Pump_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    
    /* 使能GPIOB时钟 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    
    /* 配置水泵控制引脚为推挽输出 */
    GPIO_InitStructure.GPIO_Pin = PUMP_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(PUMP_PORT, &GPIO_InitStructure);
    
    /* 初始状态：关闭水泵 */
    PUMP_PIN_OFF();
    pump_status = 0;
}

/**
  * @brief  水泵控制初始化
  */
void Pump_Init(void)
{
    /* 初始化GPIO */
    Pump_GPIO_Init();
    
    /* 初始化状态变量 */
    last_watering_end = 0;
    current_watering_start = 0;
    pump_status = 0;
    
    /* 自动灌溉配置 */
    auto_threshold = AUTO_IRRIGATION_THRESHOLD;
    auto_target = AUTO_IRRIGATION_TARGET;
    auto_enabled = ENABLE_AUTO_IRRIGATION;
    auto_state = AUTO_IRRIGATION_IDLE;
    
    /* 更新全局设备状态 */
    g_device_status.pump_status = 0;
    g_device_status.auto_mode = auto_enabled;
    g_device_status.last_watering_time = 0;
    g_device_status.current_watering_start = 0;
    
    printf("  -> 水泵控制初始化完成\r\n");
    printf("  -> 自动灌溉: %s\r\n", auto_enabled ? "启用" : "禁用");
    printf("  -> 启动阈值: %d%%, 目标湿度: %d%%\r\n", auto_threshold, auto_target);
    printf("  -> 最长浇水时间: %ds, 最短间隔: %ds\r\n", 
           MAX_WATERING_TIME / 1000, MIN_WATERING_INTERVAL / 1000);
}

/**
  * @brief  启动水泵
  */
void Pump_On(void)
{
    /* 检查是否可以启动 */
    if (!Pump_CanStart())
    {
        printf("[水泵] 启动被阻止：间隔保护中...\r\n");
        return;
    }
    
    /* 检查是否已经运行 */
    if (pump_status)
    {
        printf("[水泵] 水泵已经在运行中\r\n");
        return;
    }
    
    /* 启动水泵 */
    PUMP_PIN_ON();
    pump_status = 1;
    current_watering_start = sys_tick;
    
    /* 更新全局状态 */
    g_device_status.pump_status = 1;
    g_device_status.current_watering_start = current_watering_start;
    
    printf("[水泵] 水泵已启动\r\n");
    
    /* 通知事件 */
    NotifyEvent(IRRIGATION_EVENT_PUMP_ON, 1);
}

/**
  * @brief  停止水泵
  */
void Pump_Off(void)
{
    /* 检查是否已经停止 */
    if (!pump_status)
    {
        return;
    }
    
    /* 停止水泵 */
    PUMP_PIN_OFF();
    pump_status = 0;
    
    /* 记录结束时间 */
    last_watering_end = sys_tick;
    
    /* 更新全局状态 */
    g_device_status.pump_status = 0;
    g_device_status.last_watering_time = last_watering_end;
    g_device_status.current_watering_start = 0;
    
    /* 计算浇水时长 */
    uint32_t duration = sys_tick - current_watering_start;
    printf("[水泵] 水泵已停止，浇水时长: %lu ms\r\n", duration);
    
    /* 通知事件 */
    NotifyEvent(IRRIGATION_EVENT_PUMP_OFF, 0);
}

/**
  * @brief  切换水泵状态
  */
void Pump_Toggle(void)
{
    if (pump_status)
    {
        Pump_Off();
    }
    else
    {
        Pump_On();
    }
}

/**
  * @brief  获取水泵当前状态
  */
uint8_t Pump_GetStatus(void)
{
    return pump_status;
}

/**
  * @brief  检查水泵是否可以启动
  */
uint8_t Pump_CanStart(void)
{
    /* 如果已经在运行，不能再次启动 */
    if (pump_status)
    {
        return 0;
    }
    
    /* 检查上次浇水后的间隔 */
    if (last_watering_end > 0)
    {
        uint32_t elapsed = sys_tick - last_watering_end;
        if (elapsed < MIN_WATERING_INTERVAL)
        {
            return 0;  /* 间隔时间未到 */
        }
    }
    
    return 1;
}

/**
  * @brief  检查浇水超时
  */
void Pump_CheckTimeout(void)
{
    if (pump_status)
    {
        uint32_t duration = sys_tick - current_watering_start;
        
        if (duration >= MAX_WATERING_TIME)
        {
            /* 超时保护，强制停止 */
            printf("[水泵] [警告] 浇水超时保护触发！\r\n");
            Pump_EmergencyStop();
            
            /* 通知超时事件 */
            NotifyEvent(IRRIGATION_EVENT_TIMEOUT, 1);
        }
    }
}

/**
  * @brief  强制立即停止水泵
  */
void Pump_EmergencyStop(void)
{
    PUMP_PIN_OFF();
    pump_status = 0;
    last_watering_end = sys_tick;
    
    g_device_status.pump_status = 0;
    g_device_status.last_watering_time = last_watering_end;
    
    printf("[水泵] [紧急] 水泵已强制停止！\r\n");
}

/**
  * @brief  获取上次浇水时间
  */
uint32_t Pump_GetLastWateringTime(void)
{
    return last_watering_end;
}

/**
  * @brief  获取当前浇水持续时间
  */
uint32_t Pump_GetCurrentDuration(void)
{
    if (pump_status)
    {
        return sys_tick - current_watering_start;
    }
    return 0;
}

/* ============================================
   自动灌溉函数实现
   ============================================ */

/**
  * @brief  自动灌溉逻辑处理
  */
void Automatic_Irrigation(void)
{
    uint8_t soil_moisture;
    
    /* 检查自动模式是否启用 */
    if (!auto_enabled)
    {
        return;
    }
    
    /* 获取当前土壤湿度 */
    soil_moisture = g_sensor_data.soil_moisture;
    
    /* 状态机处理 */
    switch (auto_state)
    {
        case AUTO_IRRIGATION_IDLE:
            /* 空闲状态：检查是否需要启动 */
            if (soil_moisture < auto_threshold)
            {
                /* 湿度低于阈值，尝试启动水泵 */
                if (Pump_CanStart())
                {
                    printf("[自动灌溉] 土壤湿度(%d%%)低于阈值(%d%%)，启动浇水...\r\n",
                           soil_moisture, auto_threshold);
                    
                    Pump_On();
                    auto_state = AUTO_IRRIGATION_WATERING;
                    
                    /* 通知事件 */
                    NotifyEvent(IRRIGATION_EVENT_AUTO_START, 1);
                }
                else
                {
                    /* 无法启动（间隔保护中） */
                    auto_state = AUTO_IRRIGATION_WAITING;
                }
            }
            break;
            
        case AUTO_IRRIGATION_WATERING:
            /* 浇水状态：检查是否需要停止 */
            
            /* 首先检查超时 */
            Pump_CheckTimeout();
            
            /* 检查是否达到目标湿度 */
            if (!pump_status)
            {
                /* 水泵已停止（超时或手动停止） */
                auto_state = AUTO_IRRIGATION_IDLE;
                NotifyEvent(IRRIGATION_EVENT_AUTO_STOP, 0);
            }
            else if (soil_moisture >= auto_target)
            {
                /* 达到目标湿度，停止浇水 */
                printf("[自动灌溉] 土壤湿度(%d%%)达到目标(%d%%)，停止浇水。\r\n",
                       soil_moisture, auto_target);
                
                Pump_Off();
                auto_state = AUTO_IRRIGATION_IDLE;
                
                /* 通知事件 */
                NotifyEvent(IRRIGATION_EVENT_THRESHOLD, 1);
                NotifyEvent(IRRIGATION_EVENT_AUTO_STOP, 1);
            }
            break;
            
        case AUTO_IRRIGATION_WAITING:
            /* 等待状态：等待间隔时间过去 */
            if (Pump_CanStart())
            {
                /* 间隔时间已过，回到空闲状态重新判断 */
                auto_state = AUTO_IRRIGATION_IDLE;
            }
            break;
            
        default:
            auto_state = AUTO_IRRIGATION_IDLE;
            break;
    }
    
    /* 更新全局状态 */
    g_device_status.auto_mode = auto_enabled;
}

/**
  * @brief  启用/禁用自动灌溉模式
  */
void AutoIrrigation_Enable(uint8_t enable)
{
    auto_enabled = enable;
    g_device_status.auto_mode = enable;
    
    if (enable)
    {
        printf("[自动灌溉] 自动模式已启用\r\n");
        auto_state = AUTO_IRRIGATION_IDLE;
    }
    else
    {
        printf("[自动灌溉] 自动模式已禁用\r\n");
        /* 禁用时，如果在浇水状态，停止浇水 */
        if (auto_state == AUTO_IRRIGATION_WATERING)
        {
            Pump_Off();
        }
        auto_state = AUTO_IRRIGATION_IDLE;
    }
}

/**
  * @brief  设置自动灌溉阈值
  */
void AutoIrrigation_SetThreshold(uint8_t threshold, uint8_t target)
{
    /* 限制合理范围 */
    if (threshold < 10) threshold = 10;
    if (threshold > 70) threshold = 70;
    
    if (target < threshold + 10) target = threshold + 10;
    if (target > 90) target = 90;
    
    auto_threshold = threshold;
    auto_target = target;
    
    printf("[自动灌溉] 阈值已更新：启动%d%%, 目标%d%%\r\n", threshold, target);
}

/**
  * @brief  获取自动灌溉当前状态
  */
uint8_t AutoIrrigation_GetState(void)
{
    return auto_state;
}

/**
  * @brief  设置灌溉事件回调函数
  */
void Irrigation_SetCallback(IrrigationCallback_t callback)
{
    irrigation_callback = callback;
}

/* ============================================
   以下是main.c中引用的弱函数的实现
   ============================================ */

/*
 * 注意：这些函数在main.c中被声明为弱函数（__attribute__((weak))），
 * 当链接时发现有同名的强函数，会使用强函数的实现。
 * 这样可以避免重复定义错误。
 */

/* 这些函数已在main.c中声明为弱函数，这里不需要重复实现 */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
