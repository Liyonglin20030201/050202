/**
  ******************************************************************************
  * @file    mqtt.h
  * @brief   MQTT协议实现头文件
  * @version 1.0.0
  ******************************************************************************
  * @description
  * 本文件定义了MQTT协议的核心数据结构和函数声明，实现了
  * MQTT 3.1.1版本协议的核心功能，包括：
  * - 连接/断开MQTT Broker
  * - 订阅/取消订阅主题
  * - 发布消息
  * - 心跳保活
  * - 消息接收和解析
  ******************************************************************************
  */

#ifndef __MQTT_H
#define __MQTT_H

#ifdef __cplusplus
 extern "C" {
#endif

#include "stm32f10x.h"
#include "config.h"

/* ============================================
   MQTT协议常量定义
   ============================================ */

/* MQTT版本 */
#define MQTT_VERSION            0x04    /* MQTT 3.1.1 */

/* MQTT报文类型（固定头第一个字节高4位） */
typedef enum
{
    MQTT_MSG_CONNECT = 1,       /* 客户端请求连接服务器 */
    MQTT_MSG_CONNACK = 2,       /* 连接确认 */
    MQTT_MSG_PUBLISH = 3,       /* 发布消息 */
    MQTT_MSG_PUBACK = 4,        /* QoS1发布确认 */
    MQTT_MSG_PUBREC = 5,        /* QoS2发布接收 */
    MQTT_MSG_PUBREL = 6,        /* QoS2发布释放 */
    MQTT_MSG_PUBCOMP = 7,       /* QoS2发布完成 */
    MQTT_MSG_SUBSCRIBE = 8,     /* 订阅请求 */
    MQTT_MSG_SUBACK = 9,        /* 订阅确认 */
    MQTT_MSG_UNSUBSCRIBE = 10,  /* 取消订阅 */
    MQTT_MSG_UNSUBACK = 11,     /* 取消订阅确认 */
    MQTT_MSG_PINGREQ = 12,      /* 心跳请求 */
    MQTT_MSG_PINGRESP = 13,     /* 心跳响应 */
    MQTT_MSG_DISCONNECT = 14    /* 断开连接 */
} MQTT_MessageType_t;

/* QoS级别 */
typedef enum
{
    MQTT_QOS0 = 0,              /* 最多一次 */
    MQTT_QOS1 = 1,              /* 至少一次 */
    MQTT_QOS2 = 2               /* 恰好一次 */
} MQTT_QoSLevel_t;

/* 连接返回码 */
typedef enum
{
    MQTT_CONNACK_ACCEPTED = 0,           /* 连接已接受 */
    MQTT_CONNACK_REFUSED_VERSION = 1,    /* 协议版本不支持 */
    MQTT_CONNACK_REFUSED_ID = 2,         /* 客户端标识符拒绝 */
    MQTT_CONNACK_REFUSED_SERVER = 3,     /* 服务器不可用 */
    MQTT_CONNACK_REFUSED_BAD_USER = 4,   /* 用户名或密码错误 */
    MQTT_CONNACK_REFUSED_NOT_AUTH = 5    /* 未授权 */
} MQTT_ConnAckCode_t;

/* MQTT状态码 */
typedef enum
{
    MQTT_OK = 0,                /* 成功 */
    MQTT_ERROR = 1,             /* 错误 */
    MQTT_TIMEOUT = 2,           /* 超时 */
    MQTT_BUFFER_OVERFLOW = 3,   /* 缓冲区溢出 */
    MQTT_NOT_CONNECTED = 4      /* 未连接 */
} MQTT_StatusTypeDef;

/* ============================================
   MQTT配置结构体
   ============================================ */
typedef struct
{
    char client_id[32];          /* 客户端ID */
    char username[32];           /* 用户名 */
    char password[32];           /* 密码 */
    uint16_t keep_alive;         /* 保活时间（秒） */
    uint8_t clean_session;       /* 清除会话标志 */
    uint8_t will_flag;           /* 遗嘱标志 */
    char will_topic[64];         /* 遗嘱主题 */
    char will_message[128];      /* 遗嘱消息 */
    uint8_t will_qos;            /* 遗嘱QoS */
    uint8_t will_retain;         /* 遗嘱保留标志 */
} MQTT_ConnectConfig_t;

/* ============================================
   MQTT消息结构体
   ============================================ */
typedef struct
{
    char topic[128];             /* 主题 */
    uint8_t *payload;            /* 消息内容 */
    uint16_t payload_len;        /* 消息长度 */
    uint8_t qos;                 /* QoS级别 */
    uint8_t retain;              /* 保留标志 */
    uint8_t dup;                 /* 重复标志 */
    uint16_t packet_id;          /* 报文标识符（QoS>0时） */
} MQTT_Message_t;

/* ============================================
   接收消息回调函数类型
   ============================================ */
typedef void (*MQTT_MessageCallback_t)(MQTT_Message_t *message);

/* ============================================
   函数声明
   ============================================ */

/**
  * @brief  MQTT模块初始化
  */
void MQTT_Init(void);

/**
  * @brief  连接MQTT Broker
  * @return MQTT_OK: 连接成功, 其他: 失败
  */
MQTT_StatusTypeDef MQTT_Connect(void);

/**
  * @brief  使用指定配置连接MQTT Broker
  * @param  config: 连接配置结构
  * @return MQTT_OK: 连接成功, 其他: 失败
  */
MQTT_StatusTypeDef MQTT_ConnectWithConfig(MQTT_ConnectConfig_t *config);

/**
  * @brief  断开MQTT连接
  */
void MQTT_Disconnect(void);

/**
  * @brief  检查是否已连接
  * @return 1: 已连接, 0: 未连接
  */
uint8_t MQTT_IsConnected(void);

/**
  * @brief  订阅主题
  * @param  topic: 主题名称
  * @param  qos: QoS级别
  * @return MQTT_OK: 订阅成功, 其他: 失败
  */
MQTT_StatusTypeDef MQTT_Subscribe(const char *topic, uint8_t qos);

/**
  * @brief  订阅多个主题
  * @param  topics: 主题数组
  * @param  qos_list: QoS级别数组
  * @param  count: 主题数量
  * @return MQTT_OK: 订阅成功, 其他: 失败
  */
MQTT_StatusTypeDef MQTT_SubscribeMultiple(const char **topics, uint8_t *qos_list, uint8_t count);

/**
  * @brief  取消订阅主题
  * @param  topic: 主题名称
  * @return MQTT_OK: 成功, 其他: 失败
  */
MQTT_StatusTypeDef MQTT_Unsubscribe(const char *topic);

/**
  * @brief  发布消息
  * @param  topic: 主题
  * @param  payload: 消息内容
  * @param  payload_len: 消息长度
  * @param  qos: QoS级别
  * @param  retain: 保留标志
  * @return MQTT_OK: 发布成功, 其他: 失败
  */
MQTT_StatusTypeDef MQTT_Publish(const char *topic, const uint8_t *payload, 
                                  uint16_t payload_len, uint8_t qos, uint8_t retain);

/**
  * @brief  发布字符串消息
  * @param  topic: 主题
  * @param  message: 字符串消息
  * @param  qos: QoS级别
  * @param  retain: 保留标志
  * @return MQTT_OK: 发布成功, 其他: 失败
  */
MQTT_StatusTypeDef MQTT_PublishString(const char *topic, const char *message, 
                                        uint8_t qos, uint8_t retain);

/**
  * @brief  发布JSON格式的传感器数据
  * @note   此函数将传感器数据打包成JSON格式发布
  */
void Publish_Sensor_Data(void);

/**
  * @brief  发送心跳包
  * @return MQTT_OK: 成功, 其他: 失败
  */
MQTT_StatusTypeDef MQTT_Ping(void);

/**
  * @brief  处理MQTT消息（主循环中调用）
  * @note   此函数检查并处理接收到的MQTT消息
  */
void MQTT_Process(void);

/**
  * @brief  设置消息接收回调函数
  * @param  callback: 回调函数指针
  */
void MQTT_SetMessageCallback(MQTT_MessageCallback_t callback);

/**
  * @brief  解析MQTT控制命令
  * @param  message: 接收到的MQTT消息
  */
void MQTT_ParseControlCommand(MQTT_Message_t *message);

/* ============================================
   底层报文构建函数（内部使用）
   ============================================ */

/**
  * @brief  构建CONNECT报文
  * @param  buffer: 输出缓冲区
  * @param  buffer_size: 缓冲区大小
  * @param  config: 连接配置
  * @return 报文长度，失败返回0
  */
uint16_t MQTT_BuildConnectPacket(uint8_t *buffer, uint16_t buffer_size, 
                                   MQTT_ConnectConfig_t *config);

/**
  * @brief  构建PUBLISH报文
  * @param  buffer: 输出缓冲区
  * @param  buffer_size: 缓冲区大小
  * @param  message: 消息结构
  * @return 报文长度，失败返回0
  */
uint16_t MQTT_BuildPublishPacket(uint8_t *buffer, uint16_t buffer_size, 
                                   MQTT_Message_t *message);

/**
  * @brief  构建SUBSCRIBE报文
  * @param  buffer: 输出缓冲区
  * @param  buffer_size: 缓冲区大小
  * @param  topics: 主题数组
  * @param  qos_list: QoS数组
  * @param  count: 主题数量
  * @param  packet_id: 报文标识符
  * @return 报文长度，失败返回0
  */
uint16_t MQTT_BuildSubscribePacket(uint8_t *buffer, uint16_t buffer_size,
                                     const char **topics, uint8_t *qos_list, 
                                     uint8_t count, uint16_t packet_id);

/**
  * @brief  构建UNSUBSCRIBE报文
  * @param  buffer: 输出缓冲区
  * @param  buffer_size: 缓冲区大小
  * @param  topic: 主题
  * @param  packet_id: 报文标识符
  * @return 报文长度，失败返回0
  */
uint16_t MQTT_BuildUnsubscribePacket(uint8_t *buffer, uint16_t buffer_size,
                                       const char *topic, uint16_t packet_id);

/**
  * @brief  构建PINGREQ报文
  * @param  buffer: 输出缓冲区
  * @return 报文长度
  */
uint8_t MQTT_BuildPingPacket(uint8_t *buffer);

/**
  * @brief  构建DISCONNECT报文
  * @param  buffer: 输出缓冲区
  * @return 报文长度
  */
uint8_t MQTT_BuildDisconnectPacket(uint8_t *buffer);

/**
  * @brief  编码剩余长度
  * @param  buffer: 输出缓冲区
  * @param  length: 剩余长度值
  * @return 编码后的字节数
  */
uint8_t MQTT_EncodeLength(uint8_t *buffer, uint32_t length);

/**
  * @brief  写入UTF-8字符串到缓冲区
  * @param  buffer: 输出缓冲区
  * @param  str: 字符串
  * @return 写入的字节数
  */
uint16_t MQTT_WriteString(uint8_t *buffer, const char *str);

/* ============================================
   全局变量声明
   ============================================ */

extern MQTT_ConnectConfig_t g_mqtt_config;      /* MQTT连接配置 */
extern uint8_t g_mqtt_connected;                 /* MQTT连接状态 */
extern uint16_t g_mqtt_packet_id;                /* 当前报文标识符 */
extern uint32_t g_mqtt_last_ping;                /* 上次心跳时间 */
extern MQTT_MessageCallback_t g_mqtt_callback;   /* 消息回调函数 */

/* 外部变量 */
extern SensorData_t g_sensor_data;               /* 传感器数据 */
extern DeviceStatus_t g_device_status;           /* 设备状态 */
extern volatile uint32_t sys_tick;               /* 系统滴答 */

#ifdef __cplusplus
}
#endif

#endif /* __MQTT_H */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
