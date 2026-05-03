/**
  ******************************************************************************
  * @file    esp8266.h
  * @brief   ESP8266 WiFi模块驱动头文件（AT指令模式）
  * @version 1.0.0
  ******************************************************************************
  * @description
  * 本驱动通过AT指令控制ESP8266 WiFi模块，实现以下功能：
  * - 模块初始化和复位
  * - WiFi热点连接
  * - TCP客户端连接
  * - 数据发送和接收
  * - 连接状态查询
  ******************************************************************************
  */

#ifndef __ESP8266_H
#define __ESP8266_H

#ifdef __cplusplus
 extern "C" {
#endif

#include "stm32f10x.h"
#include "config.h"

/* ============================================
   ESP8266 状态码定义
   ============================================ */
typedef enum
{
    ESP8266_OK = 0,                /* 操作成功 */
    ESP8266_ERROR = 1,             /* 操作失败 */
    ESP8266_TIMEOUT = 2,           /* 超时 */
    ESP8266_BUSY = 3,              /* 模块忙 */
    ESP8266_NO_NETWORK = 4,        /* 无网络 */
    ESP8266_NO_CONNECTION = 5      /* 无TCP连接 */
} ESP8266_StatusTypeDef;

/* ============================================
   ESP8266 工作模式定义
   ============================================ */
typedef enum
{
    ESP8266_MODE_STATION = 1,      /* STA模式（客户端） */
    ESP8266_MODE_AP = 2,           /* AP模式（热点） */
    ESP8266_MODE_STATION_AP = 3    /* STA+AP混合模式 */
} ESP8266_WifiModeTypeDef;

/* ============================================
   ESP8266 连接状态定义
   ============================================ */
typedef enum
{
    ESP8266_LINK_IDLE = 0,         /* 空闲 */
    ESP8266_LINK_CONNECTING = 1,   /* 连接中 */
    ESP8266_LINK_CONNECTED = 2,    /* 已连接 */
    ESP8266_LINK_DISCONNECTED = 3  /* 已断开 */
} ESP8266_LinkStatusTypeDef;

/* ============================================
   ESP8266 配置结构体
   ============================================ */
typedef struct
{
    char ssid[32];                  /* WiFi名称 */
    char password[64];              /* WiFi密码 */
    char broker_ip[16];             /* MQTT Broker IP地址 */
    uint16_t broker_port;           /* MQTT Broker端口 */
    uint8_t wifi_mode;              /* WiFi模式 */
    uint8_t tcp_link_id;            /* TCP连接ID（0-4） */
} ESP8266_ConfigTypeDef;

/* ============================================
   函数声明
   ============================================ */

/**
  * @brief  ESP8266模块初始化
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_Init(void);

/**
  * @brief  复位ESP8266模块
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_Reset(void);

/**
  * @brief  发送AT测试指令
  * @return ESP8266_OK: 模块响应正常, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_SendAT(void);

/**
  * @brief  设置ESP8266工作模式
  * @param  mode: 工作模式
  *         - ESP8266_MODE_STATION: STA模式
  *         - ESP8266_MODE_AP: AP模式  
  *         - ESP8266_MODE_STATION_AP: STA+AP模式
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_SetMode(ESP8266_WifiModeTypeDef mode);

/**
  * @brief  连接WiFi热点
  * @param  ssid: WiFi名称
  * @param  password: WiFi密码
  * @return ESP8266_OK: 连接成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_ConnectAP(const char *ssid, const char *password);

/**
  * @brief  断开WiFi连接
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_DisconnectAP(void);

/**
  * @brief  查询WiFi连接状态
  * @return 1: 已连接, 0: 未连接
  */
uint8_t ESP8266_IsConnected(void);

/**
  * @brief  获取IP地址
  * @param  ip: 存储IP地址的缓冲区（至少16字节）
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_GetIPAddress(char *ip);

/**
  * @brief  获取当前IP地址（全局变量版本）
  * @return IP地址字符串指针
  */
const char* ESP8266_GetIP(void);

/**
  * @brief  建立TCP连接
  * @param  host: 服务器地址（域名或IP）
  * @param  port: 服务器端口
  * @return ESP8266_OK: 连接成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_TCPConnect(const char *host, uint16_t port);

/**
  * @brief  断开TCP连接
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_TCPDisconnect(void);

/**
  * @brief  查询TCP连接状态
  * @return 1: 已连接, 0: 未连接
  */
uint8_t ESP8266_TCPIsConnected(void);

/**
  * @brief  发送数据（透传模式）
  * @param  data: 数据缓冲区
  * @param  len: 数据长度
  * @return ESP8266_OK: 发送成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_SendData(const uint8_t *data, uint16_t len);

/**
  * @brief  发送字符串数据
  * @param  str: 字符串
  * @return ESP8266_OK: 发送成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_SendString(const char *str);

/**
  * @brief  接收数据
  * @param  buffer: 接收缓冲区
  * @param  max_len: 最大接收长度
  * @param  timeout: 超时时间（毫秒）
  * @return 实际接收到的数据长度
  */
uint16_t ESP8266_ReceiveData(uint8_t *buffer, uint16_t max_len, uint32_t timeout);

/**
  * @brief  检查是否有可用数据
  * @return 1: 有数据, 0: 无数据
  */
uint8_t ESP8266_Available(void);

/**
  * @brief  清空接收缓冲区
  */
void ESP8266_ClearBuffer(void);

/**
  * @brief  获取模块固件版本
  * @param  version: 存储版本信息的缓冲区
  * @param  max_len: 缓冲区最大长度
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_GetVersion(char *version, uint16_t max_len);

/**
  * @brief  启用/禁用多路连接
  * @param  enable: 1-启用, 0-禁用
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_SetMultipleConnection(uint8_t enable);

/**
  * @brief  进入/退出透传模式
  * @param  enable: 1-进入透传, 0-退出透传
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_SetPassthroughMode(uint8_t enable);

/* ============================================
   底层发送函数（供MQTT层调用）
   ============================================ */

/**
  * @brief  发送一个字节到ESP8266串口
  * @param  byte: 要发送的字节
  */
void ESP8266_SendByte(uint8_t byte);

/**
  * @brief  发送多个字节到ESP8266串口
  * @param  data: 数据缓冲区
  * @param  len: 数据长度
  */
void ESP8266_SendBytes(const uint8_t *data, uint16_t len);

/**
  * @brief  发送AT指令并等待响应
  * @param  cmd: AT指令字符串
  * @param  response: 期望的响应字符串
  * @param  timeout: 超时时间（毫秒）
  * @return ESP8266_OK: 收到期望响应, 其他: 失败或超时
  */
ESP8266_StatusTypeDef ESP8266_SendCommand(const char *cmd, const char *response, uint32_t timeout);

/**
  * @brief  发送AT指令并等待响应（带数据返回）
  * @param  cmd: AT指令字符串
  * @param  buffer: 存储响应的缓冲区
  * @param  max_len: 缓冲区最大长度
  * @param  timeout: 超时时间（毫秒）
  * @return ESP8266_OK: 成功, 其他: 失败或超时
  */
ESP8266_StatusTypeDef ESP8266_SendCommandWithResponse(const char *cmd, char *buffer, 
                                                          uint16_t max_len, uint32_t timeout);

/* ============================================
   全局变量声明
   ============================================ */

extern ESP8266_ConfigTypeDef g_esp8266_config;      /* ESP8266配置 */
extern uint8_t g_esp8266_rx_buffer[ESP8266_BUFFER_SIZE];  /* 接收缓冲区 */
extern uint16_t g_esp8266_rx_index;                  /* 接收索引 */
extern uint8_t g_esp8266_wifi_connected;             /* WiFi连接状态 */
extern uint8_t g_esp8266_tcp_connected;              /* TCP连接状态 */
extern char g_esp8266_ip_address[16];                 /* IP地址 */

#ifdef __cplusplus
}
#endif

#endif /* __ESP8266_H */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
