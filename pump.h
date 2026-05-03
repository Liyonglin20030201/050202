/**
  ******************************************************************************
  * @file    pump.h
  * @brief   水泵控制和自动灌溉头文件
  * @version 1.0.0
  ******************************************************************************
  * @description
  * 本文件定义了水泵控制和自动灌溉相关的数据结构和函数声明，
  * 包括：
  * - 水泵GPIO控制
  * - 自动灌溉逻辑
  * - 保护机制（最长浇水时间、最短间隔）
  ******************************************************************************
  */

#ifndef __PUMP_H
#define __PUMP_H

#ifdef __cplusplus
 extern "C" {
#endif

#include "stm32f10x.h"
#include "config.h"

/* ============================================
   水泵状态定义
   ============================================ */
typedef enum
{
    PUMP_STATUS_OFF = 0,          /* 水泵停止 */
    PUMP_STATUS_ON = 1,            /* 水泵运行 */
    PUMP_STATUS_AUTO = 2           /* 自动模式控制中 */
} Pump_StatusTypeDef;

/* ============================================
   自动灌溉状态定义
   ============================================ */
typedef enum
{
    AUTO_IRRIGATION_IDLE = 0,      /* 空闲状态 */
    AUTO_IRRIGATION_WATERING = 1,  /* 正在浇水 */
    AUTO_IRRIGATION_WAITING = 2    /* 等待间隔 */
} AutoIrrigation_StateTypeDef;

/* ============================================
   灌溉事件回调函数类型
   ============================================ */
typedef void (*IrrigationCallback_t)(uint8_t event, uint8_t status);

/* ============================================
   灌溉事件定义
   ============================================ */
#define IRRIGATION_EVENT_PUMP_ON        1    /* 水泵启动 */
#define IRRIGATION_EVENT_PUMP_OFF       2    /* 水泵停止 */
#define IRRIGATION_EVENT_AUTO_START     3    /* 自动灌溉开始 */
#define IRRIGATION_EVENT_AUTO_STOP      4    /* 自动灌溉停止 */
#define IRRIGATION_EVENT_TIMEOUT        5    /* 浇水超时保护 */
#define IRRIGATION_EVENT_THRESHOLD      6    /* 达到目标湿度 */

/* ============================================
   函数声明
   ============================================ */

/**
  * @brief  水泵控制初始化
  * @note   初始化GPIO和状态变量
  */
void Pump_Init(void);

/**
  * @brief  启动水泵
  */
void Pump_On(void);

/**
  * @brief  停止水泵
  */
void Pump_Off(void);

/**
  * @brief  切换水泵状态
  */
void Pump_Toggle(void);

/**
  * @brief  获取水泵当前状态
  * @return 1: 运行中, 0: 已停止
  */
uint8_t Pump_GetStatus(void);

/**
  * @brief  检查水泵是否可以启动
  * @return 1: 可以启动, 0: 保护中（间隔时间未到）
  */
uint8_t Pump_CanStart(void);

/* ============================================
   自动灌溉函数
   ============================================ */

/**
  * @brief  自动灌溉逻辑处理
  * @note   在主循环中定时调用，根据土壤湿度自动控制水泵
  */
void Automatic_Irrigation(void);

/**
  * @brief  启用/禁用自动灌溉模式
  * @param  enable: 1-启用, 0-禁用
  */
void AutoIrrigation_Enable(uint8_t enable);

/**
  * @brief  设置自动灌溉阈值
  * @param  threshold: 启动阈值（湿度百分比，低于此值启动）
  * @param  target: 目标湿度（达到此值停止）
  */
void AutoIrrigation_SetThreshold(uint8_t threshold, uint8_t target);

/**
  * @brief  获取自动灌溉当前状态
  * @return AutoIrrigation_StateTypeDef 状态值
  */
uint8_t AutoIrrigation_GetState(void);

/**
  * @brief  设置灌溉事件回调函数
  * @param  callback: 回调函数指针
  */
void Irrigation_SetCallback(IrrigationCallback_t callback);

/* ============================================
   保护机制函数
   ============================================ */

/**
  * @brief  检查浇水超时
  * @note   在主循环中调用，防止水泵长时间运行
  */
void Pump_CheckTimeout(void);

/**
  * @brief  强制立即停止水泵（忽略保护）
  * @note   用于紧急情况
  */
void Pump_EmergencyStop(void);

/**
  * @brief  获取上次浇水时间
  * @return 上次浇水结束的时间戳（毫秒）
  */
uint32_t Pump_GetLastWateringTime(void);

/**
  * @brief  获取当前浇水持续时间
  * @return 已浇水时间（毫秒），未浇水返回0
  */
uint32_t Pump_GetCurrentDuration(void);

/* ============================================
   GPIO操作宏（基于config.h中的定义）
   ============================================ */

/* 水泵引脚电平控制 */
#if PUMP_ACTIVE_LEVEL == 0
    #define PUMP_PIN_ON()        GPIO_ResetBits(PUMP_PORT, PUMP_PIN)
    #define PUMP_PIN_OFF()       GPIO_SetBits(PUMP_PORT, PUMP_PIN)
#else
    #define PUMP_PIN_ON()        GPIO_SetBits(PUMP_PORT, PUMP_PIN)
    #define PUMP_PIN_OFF()       GPIO_ResetBits(PUMP_PORT, PUMP_PIN)
#endif

/* 读取输出状态 */
#if PUMP_ACTIVE_LEVEL == 0
    #define PUMP_PIN_IS_ON()     (GPIO_ReadOutputDataBit(PUMP_PORT, PUMP_PIN) == Bit_RESET)
#else
    #define PUMP_PIN_IS_ON()     (GPIO_ReadOutputDataBit(PUMP_PORT, PUMP_PIN) == Bit_SET)
#endif

/* ============================================
   全局变量声明
   ============================================ */

extern DeviceStatus_t g_device_status;           /* 设备状态 */
extern SensorData_t g_sensor_data;               /* 传感器数据 */
extern volatile uint32_t sys_tick;                /* 系统滴答 */

#ifdef __cplusplus
}
#endif

#endif /* __PUMP_H */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
