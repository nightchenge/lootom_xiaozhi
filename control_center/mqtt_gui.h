#ifndef MQTT_GUI_H
#define MQTT_GUI_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <pthread.h>

#ifdef __cplusplus
extern "C" {
#endif

// 简单的信号量定义，用于兼容性
typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    int value;
} os_sem_t;

// 简单的信号量操作函数（如果需要在 control_center 中使用）
#define os_sem_post(sem) do { \
    pthread_mutex_lock(&(sem)->mutex); \
    (sem)->value = 1; \
    pthread_cond_signal(&(sem)->cond); \
    pthread_mutex_unlock(&(sem)->mutex); \
} while(0)

#define os_sem_wait(sem) do { \
    pthread_mutex_lock(&(sem.mutex)); \
    while ((sem).value == 0) { \
        pthread_cond_wait(&(sem).cond, &(sem).mutex); \
    } \
    (sem).value = 0; \
    pthread_mutex_unlock(&(sem).mutex); \
} while(0)

// // 回调函数声明
// void on_message(struct mosquitto *mosq, void *userdata, const struct mosquitto_message *msg);

// // 构建 JSON 字符串函数声明
// char *build_display_json(const char *cmd, const char *display, cJSON *data);

//界面状态定义
#define GUI_MQTT_TEST 0

// 定义屏幕状态枚举
typedef enum
{
    DIS_IDLE = 0,
    DIS_HOME,
    DIS_DIALOGUE,
    DIS_CALL,
    DIS_SMS,
    DIS_EBS,
    DIS_ELDERLY,
    DIS_MUSIC,
    DIS_FM,
    DIS_ICON,
    DIS_QRCODE,
    DIS_UPGRADE
} DISPLAY_STATE;

// 定义状态机事件枚举
typedef enum
{
    EVENT_UPDATE,
    EVENT_SWITCH
} STATE_EVENT;

// 参数结构体定义
typedef struct
{
    int *nearlink;
    int *bluetooth;
    int *platform;
    int *signal;
    int *wifi;
    int *soc;
    int *charge;
    int *temp;
    const char *location;
    const char *weather_desc;
    int *icon_code;
    int *aqi;
    int *humidity;
} HomeData;

typedef struct
{
    const char *status;
    const char *emotion;
    const char *message;
    const char *role;
} DialogueData;

typedef struct
{
    const char *title;
    const char *name;
    const char *emotion;
    const char *phonenumber;
} CallData;

typedef struct
{
    const char *smsnumber;
    const char *message;
} SmsData;
// TODO 广播协议暂定
typedef struct
{
    const char *ebmid;
    const char *type;
    const char *level;
} EbsData;

typedef struct
{
    const char *param1;
    const char *param2;
    const char *param3;
} ElderlyData;

typedef struct
{
    const char *title;
    int *volume;
    const char *start;
    const char *time;
} MusicData;

typedef struct
{
    const char *title;
    const char *frequency;
    int *rssi;
    int *volume;
} FmData;

typedef struct
{
    const char *title;
    int *icon;
} IconData;

typedef struct
{
    const char *title;
    const char *qrcode;
    const char *version;
} QrcodeData;

typedef struct
{
    const char *title;
    int *percent;
} UpgradeData;

typedef enum {
    VOLUME = 0,
    USB,
    SIM,
    SD
}IconType;

// // 创建 JSON 数据函数声明
// cJSON *create_home_data_struct(HomeData h);
// cJSON *create_dialogue_data_struct(DialogueData d);
// cJSON *create_call_data_struct(CallData c);
// cJSON *create_simple_data(const char *p1, const char *p2, const char *p3);

// 发布显示命令函数声明
void publish_display_command_raw(const char *json_str);

// 发布 ASR 消息到远程监控服务器 (用户问题)
// text: ASR 识别文本
// isEnd: 是否为最终结果
// cmdId: 命令 ID
void publish_asr_to_remote(const char *text, bool isEnd, const char *cmdId);

// 发布 Reply 消息到远程监控服务器 (小智回复)
// text: 回复文本
// isEnd: 是否为最终结果
// cmdId: 命令 ID
void publish_reply_to_remote(const char *text, bool isEnd, const char *cmdId);

// 初始化函数声明
void *mqtt_gui_init(void *param);

void seconds_to_mmss(int seconds, char *output);

// 封装改变状态的接口
void publish_home_switch(void);
int home_weather_update(void *w);
void publish_dialogue_switch(DialogueData *data);
void publish_fm_switch(FmData *data);
void publish_music_switch(MusicData *data);

#ifdef __cplusplus
}
#endif

#endif // MQTT_GUI_H
