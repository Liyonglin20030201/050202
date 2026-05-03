/**
  ******************************************************************************
  * @file    mqtt.c
  * @brief   MQTT协议实现（版本3.1.1）
  * @version 1.0.0
  ******************************************************************************
  * @description
  * 本文件实现了MQTT 3.1.1协议的核心功能，包括报文构建、连接管理、
  * 发布订阅、心跳保活等。通过ESP8266的TCP连接与MQTT Broker通信。
  ******************************************************************************
  */

#include "mqtt.h"
#include "esp8266.h"
#include <string.h>
#include <stdio.h>

/* ============================================
   全局变量定义
   ============================================ */

MQTT_ConnectConfig_t g_mqtt_config;               /* MQTT连接配置 */
uint8_t g_mqtt_connected = 0;                      /* MQTT连接状态 */
uint16_t g_mqtt_packet_id = 1;                     /* 当前报文标识符 */
uint32_t g_mqtt_last_ping = 0;                     /* 上次心跳时间 */
MQTT_MessageCallback_t g_mqtt_callback = NULL;     /* 消息回调函数 */

/* 接收缓冲区 */
#define MQTT_RX_BUFFER_SIZE    512
static uint8_t mqtt_rx_buffer[MQTT_RX_BUFFER_SIZE];
static uint16_t mqtt_rx_index = 0;

/* 外部变量声明 */
SensorData_t g_sensor_data;                        /* 传感器数据 */
DeviceStatus_t g_device_status;                     /* 设备状态 */

/* ============================================
   私有函数声明
   ============================================ */
static void Delay_MS(uint32_t ms);
static MQTT_StatusTypeDef MQTT_WaitForResponse(uint8_t msg_type, uint32_t timeout);
static void MQTT_ParseMessage(uint8_t *data, uint16_t len);
static uint16_t GetNextPacketID(void);

/* ============================================
   函数实现
   ============================================ */

/**
  * @brief  毫秒级延时
  */
static void Delay_MS(uint32_t ms)
{
    uint32_t start = sys_tick;
    while ((sys_tick - start) < ms);
}

/**
  * @brief  获取下一个报文标识符
  */
static uint16_t GetNextPacketID(void)
{
    if (g_mqtt_packet_id == 0xFFFF)
    {
        g_mqtt_packet_id = 1;
    }
    else
    {
        g_mqtt_packet_id++;
    }
    return g_mqtt_packet_id;
}

/**
  * @brief  MQTT模块初始化
  */
void MQTT_Init(void)
{
    /* 初始化配置为默认值 */
    memset(&g_mqtt_config, 0, sizeof(g_mqtt_config));
    
    /* 使用config.h中的配置 */
    strncpy(g_mqtt_config.client_id, MQTT_CLIENT_ID, sizeof(g_mqtt_config.client_id) - 1);
    strncpy(g_mqtt_config.username, MQTT_USERNAME, sizeof(g_mqtt_config.username) - 1);
    strncpy(g_mqtt_config.password, MQTT_PASSWORD, sizeof(g_mqtt_config.password) - 1);
    
    g_mqtt_config.keep_alive = MQTT_KEEP_ALIVE;
    g_mqtt_config.clean_session = 1;      /* 默认清除会话 */
    g_mqtt_config.will_flag = 0;           /* 默认无遗嘱 */
    
    g_mqtt_connected = 0;
    g_mqtt_packet_id = 1;
    g_mqtt_last_ping = 0;
    g_mqtt_callback = NULL;
    
    /* 清空接收缓冲区 */
    memset(mqtt_rx_buffer, 0, sizeof(mqtt_rx_buffer));
    mqtt_rx_index = 0;
}

/**
  * @brief  连接MQTT Broker（使用默认配置）
  */
MQTT_StatusTypeDef MQTT_Connect(void)
{
    /* 确保模块已初始化 */
    if (g_mqtt_config.client_id[0] == '\0')
    {
        MQTT_Init();
    }
    
    return MQTT_ConnectWithConfig(&g_mqtt_config);
}

/**
  * @brief  使用指定配置连接MQTT Broker
  */
MQTT_StatusTypeDef MQTT_ConnectWithConfig(MQTT_ConnectConfig_t *config)
{
    uint8_t tx_buffer[256];
    uint16_t packet_len;
    ESP8266_StatusTypeDef esp_status;
    MQTT_StatusTypeDef mqtt_status;
    
    if (config == NULL)
    {
        return MQTT_ERROR;
    }
    
    /* 断开现有连接 */
    if (g_mqtt_connected)
    {
        MQTT_Disconnect();
        Delay_MS(500);
    }
    
    /* 建立TCP连接 */
    esp_status = ESP8266_TCPConnect(MQTT_BROKER, MQTT_PORT);
    if (esp_status != ESP8266_OK)
    {
        printf("  -> [错误] 无法建立TCP连接！\r\n");
        return MQTT_ERROR;
    }
    
    Delay_MS(200);
    
    /* 构建CONNECT报文 */
    packet_len = MQTT_BuildConnectPacket(tx_buffer, sizeof(tx_buffer), config);
    if (packet_len == 0)
    {
        printf("  -> [错误] 构建CONNECT报文失败！\r\n");
        ESP8266_TCPDisconnect();
        return MQTT_ERROR;
    }
    
    /* 发送CONNECT报文 */
    printf("  -> 发送MQTT连接请求...\r\n");
    esp_status = ESP8266_SendData(tx_buffer, packet_len);
    if (esp_status != ESP8266_OK)
    {
        printf("  -> [错误] 发送CONNECT报文失败！\r\n");
        ESP8266_TCPDisconnect();
        return MQTT_ERROR;
    }
    
    /* 等待CONNACK响应 */
    printf("  -> 等待连接确认...\r\n");
    mqtt_status = MQTT_WaitForResponse(MQTT_MSG_CONNACK, 5000);
    
    if (mqtt_status == MQTT_OK)
    {
        printf("  -> MQTT连接成功！\r\n");
        g_mqtt_connected = 1;
        g_mqtt_last_ping = sys_tick;
        g_device_status.mqtt_connected = 1;
        
        /* 更新配置 */
        memcpy(&g_mqtt_config, config, sizeof(g_mqtt_config));
        
        return MQTT_OK;
    }
    else
    {
        printf("  -> [错误] MQTT连接失败！\r\n");
        g_mqtt_connected = 0;
        ESP8266_TCPDisconnect();
        return MQTT_ERROR;
    }
}

/**
  * @brief  断开MQTT连接
  */
void MQTT_Disconnect(void)
{
    uint8_t tx_buffer[16];
    uint8_t packet_len;
    
    if (g_mqtt_connected)
    {
        /* 构建DISCONNECT报文 */
        packet_len = MQTT_BuildDisconnectPacket(tx_buffer);
        
        /* 发送断开报文 */
        ESP8266_SendData(tx_buffer, packet_len);
        Delay_MS(200);
    }
    
    /* 断开TCP连接 */
    ESP8266_TCPDisconnect();
    
    /* 更新状态 */
    g_mqtt_connected = 0;
    g_device_status.mqtt_connected = 0;
}

/**
  * @brief  检查是否已连接
  */
uint8_t MQTT_IsConnected(void)
{
    return g_mqtt_connected;
}

/**
  * @brief  订阅主题
  */
MQTT_StatusTypeDef MQTT_Subscribe(const char *topic, uint8_t qos)
{
    uint8_t tx_buffer[256];
    uint16_t packet_len;
    uint16_t packet_id;
    MQTT_StatusTypeDef status;
    
    if (!g_mqtt_connected || topic == NULL)
    {
        return MQTT_NOT_CONNECTED;
    }
    
    /* 检查QoS范围 */
    if (qos > 2) qos = 2;
    
    /* 获取报文标识符 */
    packet_id = GetNextPacketID();
    
    /* 构建SUBSCRIBE报文 */
    packet_len = MQTT_BuildSubscribePacket(tx_buffer, sizeof(tx_buffer), 
                                             &topic, &qos, 1, packet_id);
    
    if (packet_len == 0)
    {
        return MQTT_ERROR;
    }
    
    /* 发送报文 */
    if (ESP8266_SendData(tx_buffer, packet_len) != ESP8266_OK)
    {
        return MQTT_ERROR;
    }
    
    /* 等待SUBACK响应 */
    status = MQTT_WaitForResponse(MQTT_MSG_SUBACK, 5000);
    
    return status;
}

/**
  * @brief  订阅多个主题
  */
MQTT_StatusTypeDef MQTT_SubscribeMultiple(const char **topics, uint8_t *qos_list, uint8_t count)
{
    uint8_t tx_buffer[512];
    uint16_t packet_len;
    uint16_t packet_id;
    MQTT_StatusTypeDef status;
    
    if (!g_mqtt_connected || topics == NULL || qos_list == NULL || count == 0)
    {
        return MQTT_NOT_CONNECTED;
    }
    
    /* 获取报文标识符 */
    packet_id = GetNextPacketID();
    
    /* 构建SUBSCRIBE报文 */
    packet_len = MQTT_BuildSubscribePacket(tx_buffer, sizeof(tx_buffer), 
                                             topics, qos_list, count, packet_id);
    
    if (packet_len == 0)
    {
        return MQTT_ERROR;
    }
    
    /* 发送报文 */
    if (ESP8266_SendData(tx_buffer, packet_len) != ESP8266_OK)
    {
        return MQTT_ERROR;
    }
    
    /* 等待SUBACK响应 */
    status = MQTT_WaitForResponse(MQTT_MSG_SUBACK, 5000);
    
    return status;
}

/**
  * @brief  取消订阅主题
  */
MQTT_StatusTypeDef MQTT_Unsubscribe(const char *topic)
{
    uint8_t tx_buffer[256];
    uint16_t packet_len;
    uint16_t packet_id;
    MQTT_StatusTypeDef status;
    
    if (!g_mqtt_connected || topic == NULL)
    {
        return MQTT_NOT_CONNECTED;
    }
    
    /* 获取报文标识符 */
    packet_id = GetNextPacketID();
    
    /* 构建UNSUBSCRIBE报文 */
    packet_len = MQTT_BuildUnsubscribePacket(tx_buffer, sizeof(tx_buffer), 
                                               topic, packet_id);
    
    if (packet_len == 0)
    {
        return MQTT_ERROR;
    }
    
    /* 发送报文 */
    if (ESP8266_SendData(tx_buffer, packet_len) != ESP8266_OK)
    {
        return MQTT_ERROR;
    }
    
    /* 等待UNSUBACK响应 */
    status = MQTT_WaitForResponse(MQTT_MSG_UNSUBACK, 5000);
    
    return status;
}

/**
  * @brief  发布消息
  */
MQTT_StatusTypeDef MQTT_Publish(const char *topic, const uint8_t *payload, 
                                  uint16_t payload_len, uint8_t qos, uint8_t retain)
{
    uint8_t tx_buffer[512];
    uint16_t packet_len;
    MQTT_Message_t message;
    
    if (!g_mqtt_connected || topic == NULL)
    {
        return MQTT_NOT_CONNECTED;
    }
    
    /* 填充消息结构 */
    memset(&message, 0, sizeof(message));
    strncpy(message.topic, topic, sizeof(message.topic) - 1);
    message.payload = (uint8_t *)payload;
    message.payload_len = payload_len;
    message.qos = qos;
    message.retain = retain;
    message.dup = 0;
    
    if (qos > 0)
    {
        message.packet_id = GetNextPacketID();
    }
    
    /* 构建PUBLISH报文 */
    packet_len = MQTT_BuildPublishPacket(tx_buffer, sizeof(tx_buffer), &message);
    if (packet_len == 0)
    {
        return MQTT_ERROR;
    }
    
    /* 发送报文 */
    if (ESP8266_SendData(tx_buffer, packet_len) != ESP8266_OK)
    {
        return MQTT_ERROR;
    }
    
    /* 如果QoS>0，等待确认 */
    if (qos == 1)
    {
        return MQTT_WaitForResponse(MQTT_MSG_PUBACK, 5000);
    }
    else if (qos == 2)
    {
        /* QoS2需要更复杂的握手，这里简化处理 */
        return MQTT_WaitForResponse(MQTT_MSG_PUBREC, 5000);
    }
    
    return MQTT_OK;
}

/**
  * @brief  发布字符串消息
  */
MQTT_StatusTypeDef MQTT_PublishString(const char *topic, const char *message, 
                                        uint8_t qos, uint8_t retain)
{
    if (message == NULL)
    {
        return MQTT_ERROR;
    }
    
    return MQTT_Publish(topic, (const uint8_t *)message, (uint16_t)strlen(message), qos, retain);
}

/**
  * @brief  发布JSON格式的传感器数据
  */
void Publish_Sensor_Data(void)
{
    char json_buffer[256];
    int json_len;
    
    if (!g_mqtt_connected)
    {
        return;
    }
    
    /* 构建JSON数据 */
    json_len = snprintf(json_buffer, sizeof(json_buffer),
        "{\"device_id\":\"%s\",\"timestamp\":%lu,"
        "\"temperature\":%.1f,\"humidity\":%.1f,"
        "\"soil_moisture\":%d,\"soil_moisture_adc\":%d,"
        "\"pump_status\":%d,\"auto_mode\":%d,"
        "\"wifi_connected\":%d,\"ip\":\"%s\"}",
        g_device_status.device_id,
        sys_tick,
        g_sensor_data.temperature,
        g_sensor_data.humidity,
        g_sensor_data.soil_moisture,
        g_sensor_data.soil_moisture_adc,
        g_device_status.pump_status,
        g_device_status.auto_mode,
        g_device_status.wifi_connected,
        g_device_status.ip_address);
    
    if (json_len > 0)
    {
        /* 发布到数据主题 */
        MQTT_PublishString(MQTT_TOPIC_DATA, json_buffer, MQTT_QOS, 0);
        
        /* 调试输出 */
        printf("\r\n[MQTT] 发布数据:\r\n");
        printf("%s\r\n", json_buffer);
    }
}

/**
  * @brief  发送心跳包
  */
MQTT_StatusTypeDef MQTT_Ping(void)
{
    uint8_t tx_buffer[16];
    uint8_t packet_len;
    
    if (!g_mqtt_connected)
    {
        return MQTT_NOT_CONNECTED;
    }
    
    /* 构建PINGREQ报文 */
    packet_len = MQTT_BuildPingPacket(tx_buffer);
    
    /* 发送报文 */
    if (ESP8266_SendData(tx_buffer, packet_len) != ESP8266_OK)
    {
        return MQTT_ERROR;
    }
    
    /* 更新心跳时间 */
    g_mqtt_last_ping = sys_tick;
    
    /* 等待PINGRESP（可选，简化处理不等待） */
    return MQTT_OK;
}

/**
  * @brief  处理MQTT消息（主循环调用）
  */
void MQTT_Process(void)
{
    uint8_t rx_buffer[512];
    uint16_t rx_len;
    
    /* 检查是否需要发送心跳 */
    if (g_mqtt_connected && g_mqtt_config.keep_alive > 0)
    {
        uint32_t ping_interval = g_mqtt_config.keep_alive * 500;  /* 一半的保活时间 */
        if ((sys_tick - g_mqtt_last_ping) > ping_interval)
        {
            MQTT_Ping();
        }
    }
    
    /* 检查是否有数据接收 */
    rx_len = ESP8266_ReceiveData(rx_buffer, sizeof(rx_buffer), 0);
    
    if (rx_len > 0)
    {
        /* 解析消息 */
        MQTT_ParseMessage(rx_buffer, rx_len);
    }
}

/**
  * @brief  设置消息接收回调函数
  */
void MQTT_SetMessageCallback(MQTT_MessageCallback_t callback)
{
    g_mqtt_callback = callback;
}

/**
  * @brief  等待指定类型的响应
  */
static MQTT_StatusTypeDef MQTT_WaitForResponse(uint8_t msg_type, uint32_t timeout)
{
    uint8_t rx_buffer[512];
    uint16_t rx_len;
    uint32_t start_time = sys_tick;
    uint8_t fixed_header;
    uint8_t response_type;
    
    while ((sys_tick - start_time) < timeout)
    {
        /* 尝试接收数据 */
        rx_len = ESP8266_ReceiveData(rx_buffer, sizeof(rx_buffer), 100);
        
        if (rx_len > 0)
        {
            /* 检查是否是完整的MQTT报文（至少2字节） */
            if (rx_len >= 2)
            {
                fixed_header = rx_buffer[0];
                response_type = (fixed_header >> 4) & 0x0F;
                
                /* 检查是否是期望的响应类型 */
                if (response_type == msg_type)
                {
                    /* 特殊处理：如果是CONNACK，检查返回码 */
                    if (msg_type == MQTT_MSG_CONNACK && rx_len >= 4)
                    {
                        uint8_t return_code = rx_buffer[3];
                        if (return_code == MQTT_CONNACK_ACCEPTED)
                        {
                            return MQTT_OK;
                        }
                        else
                        {
                            printf("     [错误] 连接被拒绝，错误码: %d\r\n", return_code);
                            return MQTT_ERROR;
                        }
                    }
                    
                    return MQTT_OK;
                }
                else if (response_type == MQTT_MSG_PUBLISH)
                {
                    /* 如果收到PUBLISH消息，解析它但继续等待 */
                    MQTT_ParseMessage(rx_buffer, rx_len);
                }
            }
        }
        
        /* 检查TCP连接状态 */
        if (!ESP8266_TCPIsConnected())
        {
            g_mqtt_connected = 0;
            return MQTT_NOT_CONNECTED;
        }
    }
    
    return MQTT_TIMEOUT;
}

/**
  * @brief  解析MQTT消息
  */
static void MQTT_ParseMessage(uint8_t *data, uint16_t len)
{
    uint8_t fixed_header;
    uint8_t msg_type;
    uint8_t flags;
    uint32_t remaining_length = 0;
    uint8_t multiplier = 1;
    uint8_t *ptr = data;
    uint8_t byte;
    uint8_t len_bytes = 0;
    MQTT_Message_t message;
    
    if (data == NULL || len < 2)
    {
        return;
    }
    
    /* 解析固定头 */
    fixed_header = *ptr++;
    msg_type = (fixed_header >> 4) & 0x0F;
    flags = fixed_header & 0x0F;
    
    /* 解析剩余长度 */
    do
    {
        if (ptr >= data + len) break;
        byte = *ptr++;
        remaining_length += (byte & 0x7F) * multiplier;
        multiplier *= 128;
        len_bytes++;
    } while ((byte & 0x80) != 0 && len_bytes < 4);
    
    /* 根据消息类型处理 */
    switch (msg_type)
    {
        case MQTT_MSG_PUBLISH:
        {
            /* 解析PUBLISH消息 */
            uint8_t qos = (flags >> 1) & 0x03;
            uint8_t retain = flags & 0x01;
            uint8_t dup = (flags >> 3) & 0x01;
            uint16_t topic_len;
            uint16_t packet_id = 0;
            uint16_t payload_len;
            uint8_t *topic_ptr;
            uint8_t *payload_ptr;
            
            memset(&message, 0, sizeof(message));
            
            /* 检查剩余数据是否足够 */
            if ((uint32_t)(ptr - data) + remaining_length > len)
            {
                break;
            }
            
            /* 读取主题长度 */
            if (ptr + 1 < data + len)
            {
                topic_len = (*ptr << 8) | *(ptr + 1);
                ptr += 2;
            }
            else
            {
                break;
            }
            
            /* 读取主题 */
            if (ptr + topic_len <= data + len)
            {
                topic_ptr = ptr;
                if (topic_len < sizeof(message.topic))
                {
                    memcpy(message.topic, topic_ptr, topic_len);
                    message.topic[topic_len] = '\0';
                }
                ptr += topic_len;
            }
            else
            {
                break;
            }
            
            /* QoS>0时读取报文标识符 */
            if (qos > 0)
            {
                if (ptr + 1 < data + len)
                {
                    packet_id = (*ptr << 8) | *(ptr + 1);
                    ptr += 2;
                }
            }
            
            /* 计算载荷长度 */
            payload_len = remaining_length - 2 - topic_len;
            if (qos > 0) payload_len -= 2;
            
            /* 读取载荷 */
            if (payload_len > 0 && ptr + payload_len <= data + len)
            {
                payload_ptr = ptr;
                
                /* 填充消息结构 */
                message.payload = payload_ptr;
                message.payload_len = payload_len;
                message.qos = qos;
                message.retain = retain;
                message.dup = dup;
                message.packet_id = packet_id;
                
                /* 调用回调函数 */
                if (g_mqtt_callback != NULL)
                {
                    g_mqtt_callback(&message);
                }
                else
                {
                    /* 默认处理控制命令 */
                    MQTT_ParseControlCommand(&message);
                }
                
                /* QoS1：发送PUBACK */
                if (qos == 1)
                {
                    uint8_t puback[4];
                    puback[0] = MQTT_MSG_PUBACK << 4;
                    puback[1] = 0x02;
                    puback[2] = (packet_id >> 8) & 0xFF;
                    puback[3] = packet_id & 0xFF;
                    ESP8266_SendData(puback, 4);
                }
            }
            
            break;
        }
        
        case MQTT_MSG_PINGRESP:
            /* 心跳响应，无需处理 */
            break;
            
        case MQTT_MSG_SUBACK:
        case MQTT_MSG_UNSUBACK:
        case MQTT_MSG_CONNACK:
        case MQTT_MSG_PUBACK:
        case MQTT_MSG_PUBREC:
        case MQTT_MSG_PUBREL:
        case MQTT_MSG_PUBCOMP:
            /* 这些已在WaitForResponse中处理 */
            break;
            
        default:
            /* 其他消息类型，忽略 */
            break;
    }
}

/**
  * @brief  解析MQTT控制命令
  */
void MQTT_ParseControlCommand(MQTT_Message_t *message)
{
    char cmd_buffer[256];
    char *cmd_ptr;
    
    if (message == NULL || message->payload == NULL)
    {
        return;
    }
    
    /* 检查是否是控制主题 */
    if (strcmp(message->topic, MQTT_TOPIC_CONTROL) != 0)
    {
        return;
    }
    
    /* 复制命令到缓冲区（确保字符串结束） */
    uint16_t copy_len = (message->payload_len < sizeof(cmd_buffer) - 1) ? 
                         message->payload_len : sizeof(cmd_buffer) - 1;
    memcpy(cmd_buffer, message->payload, copy_len);
    cmd_buffer[copy_len] = '\0';
    
    printf("\r\n[MQTT] 收到控制命令: %s\r\n", cmd_buffer);
    
    /* 解析简单命令格式：key=value */
    /* 支持的命令：
     * - pump=on      启动水泵
     * - pump=off     停止水泵
     * - pump=toggle  切换水泵状态
     * - auto=on      启用自动模式
     * - auto=off     禁用自动模式
     * - threshold=30 设置灌溉阈值
     */
    
    cmd_ptr = strtok(cmd_buffer, "=");
    if (cmd_ptr != NULL)
    {
        char *key = cmd_ptr;
        char *value = strtok(NULL, "");
        
        if (strcmp(key, "pump") == 0 && value != NULL)
        {
            if (strcmp(value, "on") == 0)
            {
                Pump_On();
            }
            else if (strcmp(value, "off") == 0)
            {
                Pump_Off();
            }
            else if (strcmp(value, "toggle") == 0)
            {
                Pump_Toggle();
            }
        }
        else if (strcmp(key, "auto") == 0 && value != NULL)
        {
            if (strcmp(value, "on") == 0)
            {
                g_device_status.auto_mode = 1;
                printf("  -> 自动模式已启用\r\n");
            }
            else if (strcmp(value, "off") == 0)
            {
                g_device_status.auto_mode = 0;
                printf("  -> 自动模式已禁用\r\n");
            }
        }
        else if (strcmp(key, "threshold") == 0 && value != NULL)
        {
            uint8_t new_threshold = (uint8_t)atoi(value);
            if (new_threshold >= 10 && new_threshold <= 80)
            {
                /* 这里可以更新阈值，实际项目中需要保存到EEPROM */
                printf("  -> 灌溉阈值设置为: %d%%\r\n", new_threshold);
            }
        }
    }
}

/* ============================================
   报文构建函数
   ============================================ */

/**
  * @brief  构建CONNECT报文
  */
uint16_t MQTT_BuildConnectPacket(uint8_t *buffer, uint16_t buffer_size, 
                                   MQTT_ConnectConfig_t *config)
{
    uint8_t *ptr = buffer;
    uint16_t remaining_length = 0;
    uint16_t len;
    uint8_t connect_flags = 0;
    uint16_t keep_alive_msb, keep_alive_lsb;
    
    if (buffer == NULL || config == NULL)
    {
        return 0;
    }
    
    /* 计算剩余长度 */
    remaining_length = 10;  /* 协议名(6) + 协议级别(1) + 连接标志(1) + 保活时间(2) */
    
    if (config->client_id[0] != '\0')
    {
        remaining_length += 2 + (uint16_t)strlen(config->client_id);
    }
    
    if (config->will_flag && config->will_topic[0] != '\0')
    {
        remaining_length += 2 + (uint16_t)strlen(config->will_topic);
        if (config->will_message[0] != '\0')
        {
            remaining_length += 2 + (uint16_t)strlen(config->will_message);
        }
    }
    
    if (config->username[0] != '\0')
    {
        remaining_length += 2 + (uint16_t)strlen(config->username);
        if (config->password[0] != '\0')
        {
            remaining_length += 2 + (uint16_t)strlen(config->password);
        }
    }
    
    /* 检查缓冲区大小 */
    if (remaining_length + 5 > buffer_size)  /* 5 = 最大固定头大小 */
    {
        return 0;
    }
    
    /* 固定头 */
    *ptr++ = (MQTT_MSG_CONNECT << 4) | 0x00;  /* 报文类型，无标志 */
    
    /* 剩余长度编码 */
    len = MQTT_EncodeLength(ptr, remaining_length);
    ptr += len;
    
    /* 可变头：协议名 */
    *ptr++ = 0x00;           /* 长度MSB */
    *ptr++ = 0x04;           /* 长度LSB */
    *ptr++ = 'M';
    *ptr++ = 'Q';
    *ptr++ = 'T';
    *ptr++ = 'T';
    
    /* 协议级别 */
    *ptr++ = MQTT_VERSION;   /* 0x04 = MQTT 3.1.1 */
    
    /* 连接标志 */
    if (config->clean_session)
    {
        connect_flags |= 0x02;
    }
    if (config->will_flag)
    {
        connect_flags |= 0x04;
        connect_flags |= (config->will_qos & 0x03) << 3;
        if (config->will_retain)
        {
            connect_flags |= 0x20;
        }
    }
    if (config->password[0] != '\0')
    {
        connect_flags |= 0x40;
    }
    if (config->username[0] != '\0')
    {
        connect_flags |= 0x80;
    }
    *ptr++ = connect_flags;
    
    /* 保活时间 */
    keep_alive_msb = (config->keep_alive >> 8) & 0xFF;
    keep_alive_lsb = config->keep_alive & 0xFF;
    *ptr++ = keep_alive_msb;
    *ptr++ = keep_alive_lsb;
    
    /* 载荷：客户端ID */
    if (config->client_id[0] != '\0')
    {
        len = MQTT_WriteString(ptr, config->client_id);
        ptr += len;
    }
    
    /* 载荷：遗嘱主题和消息 */
    if (config->will_flag && config->will_topic[0] != '\0')
    {
        len = MQTT_WriteString(ptr, config->will_topic);
        ptr += len;
        
        if (config->will_message[0] != '\0')
        {
            len = MQTT_WriteString(ptr, config->will_message);
            ptr += len;
        }
    }
    
    /* 载荷：用户名 */
    if (config->username[0] != '\0')
    {
        len = MQTT_WriteString(ptr, config->username);
        ptr += len;
    }
    
    /* 载荷：密码 */
    if (config->password[0] != '\0')
    {
        len = MQTT_WriteString(ptr, config->password);
        ptr += len;
    }
    
    return (uint16_t)(ptr - buffer);
}

/**
  * @brief  构建PUBLISH报文
  */
uint16_t MQTT_BuildPublishPacket(uint8_t *buffer, uint16_t buffer_size, 
                                   MQTT_Message_t *message)
{
    uint8_t *ptr = buffer;
    uint16_t remaining_length = 0;
    uint16_t topic_len;
    uint16_t len;
    uint8_t fixed_header;
    
    if (buffer == NULL || message == NULL || message->topic[0] == '\0')
    {
        return 0;
    }
    
    /* 计算剩余长度 */
    topic_len = (uint16_t)strlen(message->topic);
    remaining_length = 2 + topic_len;  /* 主题长度(2) + 主题内容 */
    
    if (message->qos > 0)
    {
        remaining_length += 2;  /* 报文标识符 */
    }
    
    remaining_length += message->payload_len;  /* 载荷 */
    
    /* 检查缓冲区大小 */
    if (remaining_length + 5 > buffer_size)
    {
        return 0;
    }
    
    /* 固定头 */
    fixed_header = (MQTT_MSG_PUBLISH << 4);
    if (message->dup) fixed_header |= 0x08;
    fixed_header |= ((message->qos & 0x03) << 1);
    if (message->retain) fixed_header |= 0x01;
    *ptr++ = fixed_header;
    
    /* 剩余长度编码 */
    len = MQTT_EncodeLength(ptr, remaining_length);
    ptr += len;
    
    /* 可变头：主题 */
    len = MQTT_WriteString(ptr, message->topic);
    ptr += len;
    
    /* 可变头：报文标识符（QoS>0时） */
    if (message->qos > 0)
    {
        *ptr++ = (message->packet_id >> 8) & 0xFF;
        *ptr++ = message->packet_id & 0xFF;
    }
    
    /* 载荷 */
    if (message->payload != NULL && message->payload_len > 0)
    {
        memcpy(ptr, message->payload, message->payload_len);
        ptr += message->payload_len;
    }
    
    return (uint16_t)(ptr - buffer);
}

/**
  * @brief  构建SUBSCRIBE报文
  */
uint16_t MQTT_BuildSubscribePacket(uint8_t *buffer, uint16_t buffer_size,
                                     const char **topics, uint8_t *qos_list, 
                                     uint8_t count, uint16_t packet_id)
{
    uint8_t *ptr = buffer;
    uint16_t remaining_length = 0;
    uint16_t len;
    uint8_t i;
    
    if (buffer == NULL || topics == NULL || qos_list == NULL || count == 0)
    {
        return 0;
    }
    
    /* 计算剩余长度 */
    remaining_length = 2;  /* 报文标识符 */
    
    for (i = 0; i < count; i++)
    {
        if (topics[i] != NULL)
        {
            remaining_length += 2 + (uint16_t)strlen(topics[i]) + 1;  /* 长度(2) + 主题 + QoS(1) */
        }
    }
    
    /* 检查缓冲区大小 */
    if (remaining_length + 5 > buffer_size)
    {
        return 0;
    }
    
    /* 固定头：SUBSCRIBE的固定标志必须是0x02 */
    *ptr++ = (MQTT_MSG_SUBSCRIBE << 4) | 0x02;
    
    /* 剩余长度编码 */
    len = MQTT_EncodeLength(ptr, remaining_length);
    ptr += len;
    
    /* 可变头：报文标识符 */
    *ptr++ = (packet_id >> 8) & 0xFF;
    *ptr++ = packet_id & 0xFF;
    
    /* 载荷：主题列表 */
    for (i = 0; i < count; i++)
    {
        if (topics[i] != NULL)
        {
            len = MQTT_WriteString(ptr, topics[i]);
            ptr += len;
            *ptr++ = qos_list[i] & 0x03;
        }
    }
    
    return (uint16_t)(ptr - buffer);
}

/**
  * @brief  构建UNSUBSCRIBE报文
  */
uint16_t MQTT_BuildUnsubscribePacket(uint8_t *buffer, uint16_t buffer_size,
                                       const char *topic, uint16_t packet_id)
{
    uint8_t *ptr = buffer;
    uint16_t remaining_length = 0;
    uint16_t len;
    
    if (buffer == NULL || topic == NULL)
    {
        return 0;
    }
    
    /* 计算剩余长度 */
    remaining_length = 2;  /* 报文标识符 */
    remaining_length += 2 + (uint16_t)strlen(topic);  /* 长度(2) + 主题 */
    
    /* 检查缓冲区大小 */
    if (remaining_length + 5 > buffer_size)
    {
        return 0;
    }
    
    /* 固定头：UNSUBSCRIBE的固定标志必须是0x02 */
    *ptr++ = (MQTT_MSG_UNSUBSCRIBE << 4) | 0x02;
    
    /* 剩余长度编码 */
    len = MQTT_EncodeLength(ptr, remaining_length);
    ptr += len;
    
    /* 可变头：报文标识符 */
    *ptr++ = (packet_id >> 8) & 0xFF;
    *ptr++ = packet_id & 0xFF;
    
    /* 载荷：主题 */
    len = MQTT_WriteString(ptr, topic);
    ptr += len;
    
    return (uint16_t)(ptr - buffer);
}

/**
  * @brief  构建PINGREQ报文
  */
uint8_t MQTT_BuildPingPacket(uint8_t *buffer)
{
    if (buffer == NULL) return 0;
    
    buffer[0] = (MQTT_MSG_PINGREQ << 4) | 0x00;
    buffer[1] = 0x00;  /* 剩余长度为0 */
    
    return 2;
}

/**
  * @brief  构建DISCONNECT报文
  */
uint8_t MQTT_BuildDisconnectPacket(uint8_t *buffer)
{
    if (buffer == NULL) return 0;
    
    buffer[0] = (MQTT_MSG_DISCONNECT << 4) | 0x00;
    buffer[1] = 0x00;  /* 剩余长度为0 */
    
    return 2;
}

/**
  * @brief  编码剩余长度
  */
uint8_t MQTT_EncodeLength(uint8_t *buffer, uint32_t length)
{
    uint8_t encoded_byte;
    uint8_t count = 0;
    
    if (buffer == NULL) return 0;
    
    do
    {
        encoded_byte = length % 128;
        length = length / 128;
        
        /* 如果还有更多数据需要编码，设置最高位 */
        if (length > 0)
        {
            encoded_byte |= 0x80;
        }
        
        buffer[count++] = encoded_byte;
        
    } while (length > 0 && count < 4);
    
    return count;
}

/**
  * @brief  写入UTF-8字符串
  */
uint16_t MQTT_WriteString(uint8_t *buffer, const char *str)
{
    uint16_t len;
    
    if (buffer == NULL || str == NULL)
    {
        return 0;
    }
    
    len = (uint16_t)strlen(str);
    
    /* 写入长度（MSB first） */
    buffer[0] = (len >> 8) & 0xFF;
    buffer[1] = len & 0xFF;
    
    /* 写入字符串内容 */
    memcpy(&buffer[2], str, len);
    
    return len + 2;
}

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
