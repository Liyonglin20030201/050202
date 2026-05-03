/**
  ******************************************************************************
  * @file    config.h
  * @brief   智能灌溉系统配置文件
  * @version 1.0.0
  ******************************************************************************
  * @description
  * 本文件包含了智能灌溉系统的所有配置参数，用户可以根据实际
  * 情况修改这些参数。
  ******************************************************************************
  */

#ifndef __CONFIG_H
#define __CONFIG_H

#ifdef __cplusplus
 extern "C" {
#endif

/* ============================================
   一、WiFi网络配置
   ============================================ */

/** 
  * @brief WiFi网络名称（SSID）
  * @note 请修改为您的WiFi名称
  */
#define WIFI_SSID               "YourWiFiName"

/** 
  * @brief WiFi密码
  * @note 请修改为您的WiFi密码
  */
#define WIFI_PASSWORD           "YourWiFiPassword"

/** 
  * @brief WiFi连接超时时间（毫秒）
  */
#define WIFI_CONNECT_TIMEOUT    10000

/* ============================================
   二、MQTT配置
   ============================================ */

/** 
  * @brief MQTT Broker服务器地址
  * @note 公共测试Broker地址：
  *       - test.mosquitto.org (端口: 1883)
  *       - broker.hivemq.com (端口: 1883)
  *       - mqtt.eclipse.org (端口: 1883)
  */
#define MQTT_BROKER             "test.mosquitto.org"

/** 
  * @brief MQTT Broker端口号
  * @note 标准MQTT端口：1883（未加密），8883（SSL加密）
  */
#define MQTT_PORT               1883

/** 
  * @brief MQTT客户端ID
  * @note 必须是唯一的，建议包含设备标识
  */
#define MQTT_CLIENT_ID          "STM32_Irrigation_001"

/** 
  * @brief MQTT用户名（可选，公共Broker通常不需要）
  */
#define MQTT_USERNAME           ""

/** 
  * @brief MQTT密码（可选，公共Broker通常不需要）
  */
#define MQTT_PASSWORD           ""

/** 
  * @brief MQTT保活时间（秒）
  * @note 客户端和服务器之间的最大空闲时间
  */
#define MQTT_KEEP_ALIVE         60

/** 
  * @brief MQTT主题配置
  * @note 传感器数据发布主题和控制命令订阅主题
  */
#define MQTT_TOPIC_DATA         "irrigation/sensor/data"      /* 传感器数据主题 */
#define MQTT_TOPIC_CONTROL      "irrigation/device/control"   /* 控制命令主题 */
#define MQTT_TOPIC_STATUS       "irrigation/device/status"     /* 设备状态主题 */

/** 
  * @brief MQTT QoS级别
  * @note 0: 最多一次，1: 至少一次，2: 恰好一次
  */
#define MQTT_QOS                1

/* ============================================
   三、传感器配置
   ============================================ */

/** 
  * @brief 土壤湿度传感器配置
  * @note 模拟输出连接到ADC通道
  */
#define SOIL_MOISTURE_ADC_PORT      GPIOA
#define SOIL_MOISTURE_ADC_PIN       GPIO_Pin_0       /* PA0 - ADC1 Channel 0 */
#define SOIL_MOISTURE_ADC_CHANNEL   ADC_Channel_0

/** 
  * @brief 土壤湿度校准值
  * @note 根据实际传感器校准：
  *       - 在干燥空气中测量的值（100%干燥）
  *       - 完全浸入水中的值（0%干燥 = 100%湿度）
  */
#define SOIL_MOISTURE_DRY_VALUE     4095    /* 干燥时的ADC值（约3.3V） */
#define SOIL_MOISTURE_WET_VALUE     1000    /* 湿润时的ADC值（约0.8V） */

/** 
  * @brief DHT11温湿度传感器配置
  */
#define DHT11_PORT              GPIOA
#define DHT11_PIN               GPIO_Pin_1       /* PA1 */

/* ============================================
   四、水泵控制配置
   ============================================ */

/** 
  * @brief 水泵控制引脚
  * @note 通过继电器模块控制水泵
  */
#define PUMP_PORT               GPIOB
#define PUMP_PIN                GPIO_Pin_0       /* PB0 */

/** 
  * @brief 水泵工作逻辑
  * @note 0: 低电平启动，高电平停止
  *       1: 高电平启动，低电平停止
  */
#define PUMP_ACTIVE_LEVEL       0

/** 
  * @brief 自动灌溉阈值（百分比）
  * @note 当土壤湿度低于此值时自动启动水泵
  */
#define AUTO_IRRIGATION_THRESHOLD      30      /* 30%湿度以下自动浇水 */

/** 
  * @brief 自动灌溉目标湿度（百分比）
  * @note 浇水到这个湿度值停止
  */
#define AUTO_IRRIGATION_TARGET          60      /* 目标湿度60% */

/** 
  * @brief 单次最长浇水时间（毫秒）
  * @note 防止水泵长时间工作损坏，默认60秒
  */
#define MAX_WATERING_TIME       60000

/** 
  * @brief 两次浇水的最小间隔时间（毫秒）
  * @note 防止频繁启停水泵，默认5分钟
  */
#define MIN_WATERING_INTERVAL   300000

/* ============================================
   五、LED指示灯配置
   ============================================ */

/** 
  * @brief 系统状态LED（PC13，板载LED）
  */
#define LED_PORT                GPIOC
#define LED_PIN                 GPIO_Pin_13

/** 
  * @brief LED状态定义
  * @note 0: 低电平点亮，1: 高电平点亮
  */
#define LED_ON_LEVEL            0

/** 
  * @brief LED闪烁模式
  */
#define LED_BLINK_NORMAL        1000    /* 正常运行：1秒闪烁一次 */
#define LED_BLINK_WIFI_ERROR    200     /* WiFi错误：200ms快闪 */
#define LED_BLINK_MQTT_ERROR    300     /* MQTT错误：300ms中速闪烁 */

/* ============================================
   六、ESP8266 AT指令配置
   ============================================ */

/** 
  * @brief ESP8266 AT指令超时时间（毫秒）
  */
#define AT_TIMEOUT              5000

/** 
  * @brief ESP8266接收缓冲区大小
  */
#define ESP8266_BUFFER_SIZE     512

/** 
  * @brief ESP8266 TCP连接超时时间（毫秒）
  */
#define TCP_CONNECT_TIMEOUT     10000

/* ============================================
   七、系统配置
   ============================================ */

/** 
  * @brief 数据上报间隔（毫秒）
  * @note 定时上报传感器数据到MQTT服务器
  */
#define DATA_REPORT_INTERVAL    5000    /* 每5秒上报一次 */

/** 
  * @brief 传感器读取间隔（毫秒）
  */
#define SENSOR_READ_INTERVAL    2000    /* 每2秒读取一次 */

/** 
  * @brief 是否启用自动灌溉功能
  * @note 0: 禁用，1: 启用
  */
#define ENABLE_AUTO_IRRIGATION  1

/** 
  * @brief 是否启用调试输出
  * @note 0: 禁用，1: 启用
  */
#define ENABLE_DEBUG            1

/** 
  * @brief 调试输出宏
  */
#if ENABLE_DEBUG
    #define DEBUG_PRINT(fmt, ...)  printf(fmt, ##__VA_ARGS__)
#else
    #define DEBUG_PRINT(fmt, ...)
#endif

/* ============================================
   八、辅助宏定义
   ============================================ */

/** 
  * @brief LED控制宏
  */
#if LED_ON_LEVEL == 0
    #define LED_ON()        GPIO_ResetBits(LED_PORT, LED_PIN)
    #define LED_OFF()       GPIO_SetBits(LED_PORT, LED_PIN)
    #define LED_TOGGLE()    GPIO_WriteBit(LED_PORT, LED_PIN, !GPIO_ReadOutputDataBit(LED_PORT, LED_PIN))
#else
    #define LED_ON()        GPIO_SetBits(LED_PORT, LED_PIN)
    #define LED_OFF()       GPIO_ResetBits(LED_PORT, LED_PIN)
    #define LED_TOGGLE()    GPIO_WriteBit(LED_PORT, LED_PIN, !GPIO_ReadOutputDataBit(LED_PORT, LED_PIN))
#endif

/** 
  * @brief LED闪烁宏
  */
#define LED_BLINK()           LED_TOGGLE()

/** 
  * @brief 水泵控制宏
  */
#if PUMP_ACTIVE_LEVEL == 0
    #define PUMP_ON()        GPIO_ResetBits(PUMP_PORT, PUMP_PIN)
    #define PUMP_OFF()       GPIO_SetBits(PUMP_PORT, PUMP_PIN)
#else
    #define PUMP_ON()        GPIO_SetBits(PUMP_PORT, PUMP_PIN)
    #define PUMP_OFF()       GPIO_ResetBits(PUMP_PORT, PUMP_PIN)
#endif

/** 
  * @brief 水泵状态读取宏
  */
#define PUMP_IS_ON()          (GPIO_ReadOutputDataBit(PUMP_PORT, PUMP_PIN) == PUMP_ACTIVE_LEVEL)

/* ============================================
   九、数据结构定义
   ============================================ */

/** 
  * @brief 传感器数据结构
  */
typedef struct
{
    float temperature;        /* 温度 (°C) */
    float humidity;           /* 空气湿度 (%) */
    uint16_t soil_moisture_adc;  /* 土壤湿度ADC原始值 */
    uint8_t soil_moisture;    /* 土壤湿度百分比 (%) */
    uint32_t timestamp;       /* 时间戳（系统运行时间，毫秒） */
} SensorData_t;

/** 
  * @brief 设备状态结构
  */
typedef struct
{
    uint8_t wifi_connected;    /* WiFi连接状态：0-未连接，1-已连接 */
    uint8_t mqtt_connected;    /* MQTT连接状态：0-未连接，1-已连接 */
    uint8_t pump_status;       /* 水泵状态：0-停止，1-运行 */
    uint8_t auto_mode;         /* 自动模式：0-手动，1-自动 */
    uint32_t last_watering_time;  /* 上次浇水时间 */
    uint32_t current_watering_start;  /* 当前浇水开始时间 */
    char ip_address[16];       /* IP地址 */
    char device_id[32];        /* 设备ID */
} DeviceStatus_t;

/** 
  * @brief MQTT控制命令结构
  */
typedef struct
{
    uint8_t pump_control;      /* 水泵控制：0-停止，1-启动，2-切换 */
    uint8_t auto_mode;         /* 自动模式：0-手动，1-自动 */
    uint8_t set_threshold;     /* 是否设置阈值 */
    uint8_t new_threshold;     /* 新的阈值 */
} MqttCommand_t;

/* ============================================
   十、全局变量声明
   ============================================ */

extern SensorData_t g_sensor_data;       /* 全局传感器数据 */
extern DeviceStatus_t g_device_status;   /* 全局设备状态 */
extern volatile uint32_t sys_tick;       /* 系统滴答计数器 */

#ifdef __cplusplus
}
#endif

#endif /* __CONFIG_H */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
