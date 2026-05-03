/**
  ******************************************************************************
  * @file    esp8266.c
  * @brief   ESP8266 WiFi模块驱动实现（AT指令模式）
  * @version 1.0.0
  ******************************************************************************
  * @description
  * 本文件实现了ESP8266 WiFi模块的AT指令驱动，通过USART2与
  * ESP8266模块通信。支持以下功能：
  * - 模块初始化和复位
  * - WiFi连接管理
  * - TCP连接管理
  * - 数据透传
  ******************************************************************************
  */

#include "esp8266.h"
#include <string.h>
#include <stdio.h>

/* ============================================
   全局变量定义
   ============================================ */

ESP8266_ConfigTypeDef g_esp8266_config;                  /* ESP8266配置结构 */
uint8_t g_esp8266_rx_buffer[ESP8266_BUFFER_SIZE];       /* 接收缓冲区 */
uint16_t g_esp8266_rx_index = 0;                          /* 接收索引 */
uint8_t g_esp8266_wifi_connected = 0;                     /* WiFi连接状态 */
uint8_t g_esp8266_tcp_connected = 0;                      /* TCP连接状态 */
char g_esp8266_ip_address[16] = "0.0.0.0";                /* IP地址 */

/* 外部变量声明 */
extern volatile uint32_t sys_tick;

/* ============================================
   私有函数声明
   ============================================ */
static void Delay_MS(uint32_t ms);
static uint8_t Find_String(const char *str, const char *target);
static void Flush_USART2(void);

/* ============================================
   函数实现
   ============================================ */

/**
  * @brief  毫秒级延时（使用系统滴答）
  * @param  ms: 延时毫秒数
  */
static void Delay_MS(uint32_t ms)
{
    uint32_t start = sys_tick;
    while ((sys_tick - start) < ms);
}

/**
  * @brief  在字符串中查找目标子串
  * @param  str: 源字符串
  * @param  target: 目标子串
  * @return 1: 找到, 0: 未找到
  */
static uint8_t Find_String(const char *str, const char *target)
{
    if (str == NULL || target == NULL) return 0;
    return (strstr(str, target) != NULL);
}

/**
  * @brief  清空USART2接收缓冲区
  */
static void Flush_USART2(void)
{
    while (USART_GetFlagStatus(USART2, USART_FLAG_RXNE) == SET)
    {
        USART_ReceiveData(USART2);
    }
}

/**
  * @brief  ESP8266模块初始化
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_Init(void)
{
    ESP8266_StatusTypeDef status;
    
    /* 初始化配置结构 */
    memset(&g_esp8266_config, 0, sizeof(g_esp8266_config));
    g_esp8266_config.wifi_mode = ESP8266_MODE_STATION;
    g_esp8266_config.tcp_link_id = 0;
    
    /* 清空接收缓冲区 */
    ESP8266_ClearBuffer();
    
    /* 复位模块 */
    printf("  -> 复位ESP8266模块...\r\n");
    status = ESP8266_Reset();
    if (status != ESP8266_OK)
    {
        printf("     [警告] 复位可能失败，继续尝试...\r\n");
    }
    
    Delay_MS(1000);
    
    /* 测试AT指令 */
    printf("  -> 发送AT测试指令...\r\n");
    status = ESP8266_SendAT();
    if (status != ESP8266_OK)
    {
        printf("     [错误] AT指令无响应！请检查接线和波特率。\r\n");
        return ESP8266_ERROR;
    }
    printf("     AT响应正常！\r\n");
    
    /* 设置为STA模式 */
    printf("  -> 设置为STA模式...\r\n");
    status = ESP8266_SetMode(ESP8266_MODE_STATION);
    if (status != ESP8266_OK)
    {
        printf("     [警告] 模式设置可能失败...\r\n");
    }
    
    /* 关闭多路连接（单连接模式） */
    ESP8266_SetMultipleConnection(0);
    
    return ESP8266_OK;
}

/**
  * @brief  复位ESP8266模块
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_Reset(void)
{
    /* 发送复位指令 */
    ESP8266_SendCommand("AT+RST\r\n", "ready", 5000);
    
    /* 等待模块启动 */
    Delay_MS(2000);
    
    /* 清空缓冲区 */
    ESP8266_ClearBuffer();
    
    /* 更新状态 */
    g_esp8266_wifi_connected = 0;
    g_esp8266_tcp_connected = 0;
    
    return ESP8266_OK;
}

/**
  * @brief  发送AT测试指令
  * @return ESP8266_OK: 模块响应正常, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_SendAT(void)
{
    return ESP8266_SendCommand("AT\r\n", "OK", 1000);
}

/**
  * @brief  设置ESP8266工作模式
  * @param  mode: 工作模式
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_SetMode(ESP8266_WifiModeTypeDef mode)
{
    char cmd[32];
    
    /* 构造指令：AT+CWMODE_CUR=<mode> */
    sprintf(cmd, "AT+CWMODE_CUR=%d\r\n", mode);
    
    return ESP8266_SendCommand(cmd, "OK", 2000);
}

/**
  * @brief  连接WiFi热点
  * @param  ssid: WiFi名称
  * @param  password: WiFi密码
  * @return ESP8266_OK: 连接成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_ConnectAP(const char *ssid, const char *password)
{
    char cmd[128];
    ESP8266_StatusTypeDef status;
    
    /* 断开现有连接 */
    ESP8266_DisconnectAP();
    Delay_MS(500);
    
    /* 构造连接指令：AT+CWJAP_CUR="ssid","password" */
    sprintf(cmd, "AT+CWJAP_CUR=\"%s\",\"%s\"\r\n", ssid, password);
    
    printf("  -> 正在连接WiFi \"%s\"...\r\n", ssid);
    
    /* 发送连接指令，等待时间较长 */
    status = ESP8266_SendCommand(cmd, "WIFI GOT IP", WIFI_CONNECT_TIMEOUT);
    
    if (status == ESP8266_OK)
    {
        printf("  -> WiFi连接成功！\r\n");
        g_esp8266_wifi_connected = 1;
        
        /* 获取并保存IP地址 */
        ESP8266_GetIPAddress(g_esp8266_ip_address);
        printf("  -> IP地址: %s\r\n", g_esp8266_ip_address);
    }
    else
    {
        printf("  -> [错误] WiFi连接失败！\r\n");
        g_esp8266_wifi_connected = 0;
    }
    
    return status;
}

/**
  * @brief  断开WiFi连接
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_DisconnectAP(void)
{
    ESP8266_StatusTypeDef status;
    
    status = ESP8266_SendCommand("AT+CWQAP\r\n", "OK", 3000);
    
    if (status == ESP8266_OK)
    {
        g_esp8266_wifi_connected = 0;
        g_esp8266_tcp_connected = 0;
    }
    
    return status;
}

/**
  * @brief  查询WiFi连接状态
  * @return 1: 已连接, 0: 未连接
  */
uint8_t ESP8266_IsConnected(void)
{
    char response[256];
    ESP8266_StatusTypeDef status;
    
    /* 发送查询指令 */
    status = ESP8266_SendCommandWithResponse("AT+CWSTATUS?\r\n", response, 256, 2000);
    
    if (status == ESP8266_OK)
    {
        /* 检查响应中是否包含"STATUS:2"或"STATUS:3"（已连接） */
        if (strstr(response, "STATUS:2") || strstr(response, "STATUS:3"))
        {
            g_esp8266_wifi_connected = 1;
            return 1;
        }
    }
    
    g_esp8266_wifi_connected = 0;
    return 0;
}

/**
  * @brief  获取IP地址
  * @param  ip: 存储IP地址的缓冲区
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_GetIPAddress(char *ip)
{
    char response[256];
    char *ip_start;
    ESP8266_StatusTypeDef status;
    
    /* 发送查询指令 */
    status = ESP8266_SendCommandWithResponse("AT+CIFSR\r\n", response, 256, 2000);
    
    if (status == ESP8266_OK)
    {
        /* 查找IP地址（在"+CIFSR:STAIP,"之后） */
        ip_start = strstr(response, "STAIP,");
        if (ip_start != NULL)
        {
            ip_start += 6;  /* 跳过"STAIP," */
            
            /* 提取引号之间的IP地址 */
            char *quote1 = strchr(ip_start, '\"');
            if (quote1 != NULL)
            {
                char *quote2 = strchr(quote1 + 1, '\"');
                if (quote2 != NULL)
                {
                    int len = quote2 - quote1 - 1;
                    if (len < 16)
                    {
                        strncpy(ip, quote1 + 1, len);
                        ip[len] = '\0';
                        return ESP8266_OK;
                    }
                }
            }
        }
    }
    
    strcpy(ip, "0.0.0.0");
    return ESP8266_ERROR;
}

/**
  * @brief  获取当前IP地址
  * @return IP地址字符串指针
  */
const char* ESP8266_GetIP(void)
{
    return g_esp8266_ip_address;
}

/**
  * @brief  建立TCP连接
  * @param  host: 服务器地址
  * @param  port: 服务器端口
  * @return ESP8266_OK: 连接成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_TCPConnect(const char *host, uint16_t port)
{
    char cmd[128];
    ESP8266_StatusTypeDef status;
    
    /* 先断开现有连接 */
    ESP8266_TCPDisconnect();
    Delay_MS(200);
    
    /* 构造连接指令：AT+CIPSTART="TCP","host",port */
    sprintf(cmd, "AT+CIPSTART=\"TCP\",\"%s\",%d\r\n", host, port);
    
    printf("  -> 连接TCP服务器: %s:%d...\r\n", host, port);
    
    /* 发送连接指令 */
    status = ESP8266_SendCommand(cmd, "CONNECT", TCP_CONNECT_TIMEOUT);
    
    if (status == ESP8266_OK)
    {
        printf("  -> TCP连接成功！\r\n");
        g_esp8266_tcp_connected = 1;
    }
    else
    {
        printf("  -> [错误] TCP连接失败！\r\n");
        g_esp8266_tcp_connected = 0;
    }
    
    return status;
}

/**
  * @brief  断开TCP连接
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_TCPDisconnect(void)
{
    ESP8266_StatusTypeDef status;
    
    status = ESP8266_SendCommand("AT+CIPCLOSE\r\n", "CLOSED", 3000);
    
    /* 无论是否成功，都标记为断开 */
    g_esp8266_tcp_connected = 0;
    
    return ESP8266_OK;
}

/**
  * @brief  查询TCP连接状态
  * @return 1: 已连接, 0: 未连接
  */
uint8_t ESP8266_TCPIsConnected(void)
{
    return g_esp8266_tcp_connected;
}

/**
  * @brief  发送数据（使用AT+CIPSEND）
  * @param  data: 数据缓冲区
  * @param  len: 数据长度
  * @return ESP8266_OK: 发送成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_SendData(const uint8_t *data, uint16_t len)
{
    char cmd[32];
    ESP8266_StatusTypeDef status;
    
    if (data == NULL || len == 0)
    {
        return ESP8266_ERROR;
    }
    
    /* 构造发送指令：AT+CIPSEND=<length> */
    sprintf(cmd, "AT+CIPSEND=%d\r\n", len);
    
    /* 发送指令，等待">"响应 */
    status = ESP8266_SendCommand(cmd, ">", 2000);
    
    if (status != ESP8266_OK)
    {
        printf("     [错误] 发送准备失败！\r\n");
        return ESP8266_ERROR;
    }
    
    Delay_MS(10);
    
    /* 发送实际数据 */
    ESP8266_SendBytes(data, len);
    
    /* 等待发送完成响应（"SEND OK"） */
    status = ESP8266_SendCommand("", "SEND OK", 5000);
    
    if (status != ESP8266_OK)
    {
        /* 可能超时或发送失败 */
        return ESP8266_TIMEOUT;
    }
    
    return ESP8266_OK;
}

/**
  * @brief  发送字符串数据
  * @param  str: 字符串
  * @return ESP8266_OK: 发送成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_SendString(const char *str)
{
    if (str == NULL)
    {
        return ESP8266_ERROR;
    }
    
    return ESP8266_SendData((const uint8_t *)str, (uint16_t)strlen(str));
}

/**
  * @brief  接收数据
  * @param  buffer: 接收缓冲区
  * @param  max_len: 最大接收长度
  * @param  timeout: 超时时间（毫秒）
  * @return 实际接收到的数据长度
  */
uint16_t ESP8266_ReceiveData(uint8_t *buffer, uint16_t max_len, uint32_t timeout)
{
    uint16_t received = 0;
    uint32_t start_time = sys_tick;
    
    if (buffer == NULL || max_len == 0)
    {
        return 0;
    }
    
    /* 检查是否有+IPD数据 */
    /* ESP8266收到网络数据时会发送：+IPD,<len>:<data> */
    
    while ((sys_tick - start_time) < timeout)
    {
        if (g_esp8266_rx_index > 0)
        {
            /* 暂时禁用中断，安全访问缓冲区 */
            __disable_irq();
            
            /* 查找+IPD头 */
            char *ipd_ptr = strstr((char *)g_esp8266_rx_buffer, "+IPD,");
            
            if (ipd_ptr != NULL)
            {
                /* 解析数据长度 */
                int data_len = 0;
                char *len_ptr = ipd_ptr + 5;  /* 跳过"+IPD," */
                
                while (*len_ptr >= '0' && *len_ptr <= '9')
                {
                    data_len = data_len * 10 + (*len_ptr - '0');
                    len_ptr++;
                }
                
                /* 找到冒号 */
                char *colon_ptr = strchr(ipd_ptr, ':');
                if (colon_ptr != NULL)
                {
                    colon_ptr++;  /* 指向数据开始 */
                    
                    /* 计算实际可用数据长度 */
                    int actual_len = (int)((char *)g_esp8266_rx_buffer + g_esp8266_rx_index - colon_ptr);
                    if (actual_len > data_len) actual_len = data_len;
                    if (actual_len > max_len) actual_len = max_len;
                    
                    /* 复制数据 */
                    memcpy(buffer, colon_ptr, actual_len);
                    received = actual_len;
                    
                    /* 移动缓冲区剩余数据（或清空） */
                    /* 简化处理：清空整个缓冲区 */
                    g_esp8266_rx_index = 0;
                    memset(g_esp8266_rx_buffer, 0, ESP8266_BUFFER_SIZE);
                    
                    __enable_irq();
                    return received;
                }
            }
            
            __enable_irq();
        }
        
        Delay_MS(1);
    }
    
    return received;
}

/**
  * @brief  检查是否有可用数据
  * @return 1: 有数据, 0: 无数据
  */
uint8_t ESP8266_Available(void)
{
    return (g_esp8266_rx_index > 0) ? 1 : 0;
}

/**
  * @brief  清空接收缓冲区
  */
void ESP8266_ClearBuffer(void)
{
    __disable_irq();
    g_esp8266_rx_index = 0;
    memset(g_esp8266_rx_buffer, 0, ESP8266_BUFFER_SIZE);
    __enable_irq();
    
    /* 同时清空串口硬件FIFO */
    Flush_USART2();
}

/**
  * @brief  获取模块固件版本
  * @param  version: 存储版本信息的缓冲区
  * @param  max_len: 缓冲区最大长度
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_GetVersion(char *version, uint16_t max_len)
{
    char response[256];
    ESP8266_StatusTypeDef status;
    
    status = ESP8266_SendCommandWithResponse("AT+GMR\r\n", response, 256, 2000);
    
    if (status == ESP8266_OK && version != NULL)
    {
        /* 复制版本信息（去掉前后的空行和"OK"） */
        char *ok_ptr = strstr(response, "OK");
        if (ok_ptr != NULL)
        {
            *ok_ptr = '\0';
        }
        strncpy(version, response, max_len - 1);
        version[max_len - 1] = '\0';
        return ESP8266_OK;
    }
    
    return ESP8266_ERROR;
}

/**
  * @brief  启用/禁用多路连接
  * @param  enable: 1-启用, 0-禁用
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_SetMultipleConnection(uint8_t enable)
{
    char cmd[32];
    
    sprintf(cmd, "AT+CIPMUX=%d\r\n", enable);
    
    return ESP8266_SendCommand(cmd, "OK", 2000);
}

/**
  * @brief  进入/退出透传模式
  * @param  enable: 1-进入透传, 0-退出透传
  * @return ESP8266_OK: 成功, 其他: 失败
  */
ESP8266_StatusTypeDef ESP8266_SetPassthroughMode(uint8_t enable)
{
    if (enable)
    {
        return ESP8266_SendCommand("AT+CIPMODE=1\r\n", "OK", 2000);
    }
    else
    {
        /* 退出透传需要发送"+++" */
        ESP8266_SendString("+++");
        Delay_MS(1000);
        return ESP8266_SendCommand("AT+CIPMODE=0\r\n", "OK", 2000);
    }
}

/* ============================================
   底层发送函数
   ============================================ */

/**
  * @brief  发送一个字节到ESP8266串口
  * @param  byte: 要发送的字节
  */
void ESP8266_SendByte(uint8_t byte)
{
    while (USART_GetFlagStatus(USART2, USART_FLAG_TXE) == RESET);
    USART_SendData(USART2, byte);
}

/**
  * @brief  发送多个字节到ESP8266串口
  * @param  data: 数据缓冲区
  * @param  len: 数据长度
  */
void ESP8266_SendBytes(const uint8_t *data, uint16_t len)
{
    uint16_t i;
    
    for (i = 0; i < len; i++)
    {
        ESP8266_SendByte(data[i]);
    }
}

/**
  * @brief  发送AT指令并等待响应
  * @param  cmd: AT指令字符串
  * @param  response: 期望的响应字符串
  * @param  timeout: 超时时间（毫秒）
  * @return ESP8266_OK: 收到期望响应, 其他: 失败或超时
  */
ESP8266_StatusTypeDef ESP8266_SendCommand(const char *cmd, const char *response, uint32_t timeout)
{
    uint32_t start_time;
    
    /* 清空缓冲区 */
    ESP8266_ClearBuffer();
    
    /* 发送指令 */
    if (cmd != NULL && strlen(cmd) > 0)
    {
        ESP8266_SendString(cmd);
    }
    
    /* 等待响应 */
    start_time = sys_tick;
    
    while ((sys_tick - start_time) < timeout)
    {
        __disable_irq();
        if (g_esp8266_rx_index > 0)
        {
            /* 检查是否包含期望的响应 */
            if (response != NULL && strlen(response) > 0)
            {
                if (strstr((char *)g_esp8266_rx_buffer, response) != NULL)
                {
                    __enable_irq();
                    return ESP8266_OK;
                }
            }
            
            /* 检查是否有错误响应 */
            if (strstr((char *)g_esp8266_rx_buffer, "ERROR") != NULL)
            {
                __enable_irq();
                return ESP8266_ERROR;
            }
            
            /* 检查是否有FAIL响应 */
            if (strstr((char *)g_esp8266_rx_buffer, "FAIL") != NULL)
            {
                __enable_irq();
                return ESP8266_ERROR;
            }
        }
        __enable_irq();
        
        Delay_MS(1);
    }
    
    return ESP8266_TIMEOUT;
}

/**
  * @brief  发送AT指令并获取完整响应
  * @param  cmd: AT指令字符串
  * @param  buffer: 存储响应的缓冲区
  * @param  max_len: 缓冲区最大长度
  * @param  timeout: 超时时间（毫秒）
  * @return ESP8266_OK: 成功, 其他: 失败或超时
  */
ESP8266_StatusTypeDef ESP8266_SendCommandWithResponse(const char *cmd, char *buffer, 
                                                          uint16_t max_len, uint32_t timeout)
{
    uint32_t start_time;
    uint16_t last_index = 0;
    uint8_t stable_count = 0;
    
    if (buffer == NULL)
    {
        return ESP8266_ERROR;
    }
    
    /* 清空缓冲区 */
    ESP8266_ClearBuffer();
    memset(buffer, 0, max_len);
    
    /* 发送指令 */
    if (cmd != NULL && strlen(cmd) > 0)
    {
        ESP8266_SendString(cmd);
    }
    
    /* 等待响应（等待数据稳定，即一段时间内没有新数据） */
    start_time = sys_tick;
    
    while ((sys_tick - start_time) < timeout)
    {
        __disable_irq();
        
        if (g_esp8266_rx_index != last_index)
        {
            last_index = g_esp8266_rx_index;
            stable_count = 0;
        }
        else
        {
            stable_count++;
        }
        
        __enable_irq();
        
        /* 如果数据稳定超过50ms，认为接收完成 */
        if (stable_count > 50 && last_index > 0)
        {
            break;
        }
        
        Delay_MS(1);
    }
    
    /* 复制响应数据 */
    __disable_irq();
    if (g_esp8266_rx_index > 0)
    {
        uint16_t copy_len = (g_esp8266_rx_index < max_len - 1) ? g_esp8266_rx_index : (max_len - 1);
        memcpy(buffer, g_esp8266_rx_buffer, copy_len);
        buffer[copy_len] = '\0';
        __enable_irq();
        return ESP8266_OK;
    }
    __enable_irq();
    
    return ESP8266_TIMEOUT;
}

/* ============================================
   USART2中断服务函数
   ============================================ */

/**
  * @brief  USART2中断服务函数
  * @note   接收ESP8266返回的数据
  */
void USART2_IRQHandler(void)
{
    uint8_t byte;
    
    if (USART_GetITStatus(USART2, USART_IT_RXNE) != RESET)
    {
        byte = USART_ReceiveData(USART2);
        
        /* 存入缓冲区 */
        if (g_esp8266_rx_index < ESP8266_BUFFER_SIZE - 1)
        {
            g_esp8266_rx_buffer[g_esp8266_rx_index++] = byte;
            g_esp8266_rx_buffer[g_esp8266_rx_index] = '\0';
        }
        else
        {
            /* 缓冲区溢出，清空（保留最后部分） */
            memmove(g_esp8266_rx_buffer, g_esp8266_rx_buffer + (ESP8266_BUFFER_SIZE / 2), 
                    ESP8266_BUFFER_SIZE / 2);
            g_esp8266_rx_index = ESP8266_BUFFER_SIZE / 2;
            g_esp8266_rx_buffer[g_esp8266_rx_index++] = byte;
            g_esp8266_rx_buffer[g_esp8266_rx_index] = '\0';
        }
        
        USART_ClearITPendingBit(USART2, USART_IT_RXNE);
    }
}

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
