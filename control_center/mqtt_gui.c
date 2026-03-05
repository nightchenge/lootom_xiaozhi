#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mosquitto.h"
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include "cJSON.h"
#include "mqtt_gui.h"

#define MQTT_HOST "localhost"
#define MQTT_PORT 1883
#define KEEP_ALIVE 60
#define DISPLAY_TOPIC "ui/display"
#define RESPONSE_TOPIC "ui/response"

// 远程监控 MQTT 配置
#define REMOTE_MQTT_HOST "218.90.141.146"
#define REMOTE_MQTT_PORT 11883
#define REMOTE_MQTT_TOPIC_ASR   "monitor/868667087545130/asr"    // 用户问题
#define REMOTE_MQTT_TOPIC_REPLY "monitor/868667087545130/reply"  // 小智回复

typedef struct
{
    struct mosquitto *mosq;
    struct mosquitto *remote_mosq;  // 远程监控 MQTT 客户端
    pthread_t thread_id;
    bool running;
    DISPLAY_STATE display_state;
    HomeData home_data;
    struct
    {
        int temp;
        char condition[32];
        int code;
        int aqi;
        int humidity;
    } weather;
} mqtt_gui_client_t;

static mqtt_gui_client_t s_mqtt_client = {
    .mosq = NULL,
    .remote_mosq = NULL,
    .display_state = DIS_HOME,
    .running = false,
    .weather.temp = 20,
    .weather.code = 0,
    .weather.condition = "晴",
    .weather.humidity = 50,
    .weather.aqi = 50,
};

char get_display_state()
{
    return s_mqtt_client.display_state;
}

void set_display_state(DISPLAY_STATE state)
{
    s_mqtt_client.display_state = state;
}

void on_message_gui(struct mosquitto *mosq, void *userdata, const struct mosquitto_message *msg)
{
    if (strcmp(msg->topic, RESPONSE_TOPIC) == 0)
    {
        printf("收到响应: %s\n", (char *)msg->payload);
    }
}

char *build_display_json(const char *cmd, const char *display, cJSON *data)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "cmd", cmd);
    cJSON_AddStringToObject(root, "display", display);
    if (data)
    {
        cJSON_AddItemToObject(root, "data", data);
    }
    char *json_str = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    return json_str;
}

// 使用结构体参数构造 JSON，支持可选字段
cJSON *create_home_data_struct(HomeData h)
{
    cJSON *data = cJSON_CreateObject();
    if (h.nearlink)
        cJSON_AddNumberToObject(data, "nearlink", *h.nearlink);
    if (h.bluetooth)
        cJSON_AddNumberToObject(data, "bluetooth", *h.bluetooth);
    if (h.platform)
        cJSON_AddNumberToObject(data, "platform", *h.platform);
    if (h.signal)
        cJSON_AddNumberToObject(data, "signal", *h.signal);
    if (h.wifi)
        cJSON_AddNumberToObject(data, "wifi", *h.wifi);
    if (h.soc)
        cJSON_AddNumberToObject(data, "soc", *h.soc);
    if (h.charge)
        cJSON_AddNumberToObject(data, "charge", *h.charge);

    if (h.temp || h.location || h.weather_desc || h.icon_code || h.aqi || h.humidity)
    {
        cJSON *weather = cJSON_CreateObject();
        if (h.temp)
            cJSON_AddNumberToObject(weather, "temp", *h.temp);
        if (h.location)
            cJSON_AddStringToObject(weather, "location", h.location);
        if (h.weather_desc)
            cJSON_AddStringToObject(weather, "condition", h.weather_desc);
        if (h.icon_code)
            cJSON_AddNumberToObject(weather, "code", *h.icon_code);
        if (h.aqi)
            cJSON_AddNumberToObject(weather, "aqi", *h.aqi);
        if (h.humidity)
            cJSON_AddNumberToObject(weather, "humidity", *h.humidity);
        cJSON_AddItemToObject(data, "weather", weather);
    }

    return data;
}

cJSON *create_dialogue_data_struct(DialogueData d)
{
    cJSON *data = cJSON_CreateObject();
    if (d.status)
        cJSON_AddStringToObject(data, "status", d.status);
    if (d.emotion)
        cJSON_AddStringToObject(data, "emotion", d.emotion);
    if (d.message)
        cJSON_AddStringToObject(data, "message", d.message);
    if (d.role)
        cJSON_AddStringToObject(data, "role", d.role);
    return data;
}

cJSON *create_call_data_struct(CallData c)
{
    cJSON *data = cJSON_CreateObject();
    if (c.name)
        cJSON_AddStringToObject(data, "name", c.name);
    if (c.emotion)
        cJSON_AddStringToObject(data, "emotion", c.emotion);
    if (c.phonenumber)
        cJSON_AddStringToObject(data, "phonenumber", c.phonenumber);
    return data;
}

cJSON *create_sms_data_struct(SmsData s)
{
    cJSON *data = cJSON_CreateObject();
    if (s.smsnumber)
        cJSON_AddStringToObject(data, "smsnumber", s.smsnumber);
    if (s.message)
        cJSON_AddStringToObject(data, "message", s.message);
    return data;
}

cJSON *create_music_data_struct(MusicData m)
{
    cJSON *data = cJSON_CreateObject();
    if (m.title)
        cJSON_AddStringToObject(data, "title", m.title);
    if (m.volume)
        cJSON_AddNumberToObject(data, "volume", *m.volume);
    if (m.start)
        cJSON_AddStringToObject(data, "start", m.start);
    if (m.time)
        cJSON_AddStringToObject(data, "time", m.time);
    return data;
}

cJSON *create_fm_data_struct(FmData f)
{
    cJSON *data = cJSON_CreateObject();
    if (f.title)
        cJSON_AddStringToObject(data, "title", f.title);
    if (f.frequency)
        cJSON_AddStringToObject(data, "frequency", f.frequency);
    if (f.rssi)
        cJSON_AddNumberToObject(data, "rssi", *f.rssi);
    if (f.volume)
        cJSON_AddNumberToObject(data, "volume", *f.volume);
    return data;
}

cJSON *create_icon_data_struct(IconData i)
{
    cJSON *data = cJSON_CreateObject();
    if (i.title)
        cJSON_AddStringToObject(data, "title", i.title);
    if (i.icon)
        cJSON_AddNumberToObject(data, "icon", *i.icon);
    return data;
}

cJSON *create_qrcode_data_struct(QrcodeData q)
{
    cJSON *data = cJSON_CreateObject();
    if (q.title)
        cJSON_AddStringToObject(data, "title", q.title);
    if (q.qrcode)
        cJSON_AddStringToObject(data, "qrcode", q.qrcode);
    if (q.version)
        cJSON_AddStringToObject(data, "version", q.version);
    return data;
}

cJSON *create_upgrade_data_struct(UpgradeData u)
{
    cJSON *data = cJSON_CreateObject();
    if (u.title)
        cJSON_AddStringToObject(data, "title", u.title);
    if (u.percent)
        cJSON_AddNumberToObject(data, "percent", *u.percent);
    return data;
}

cJSON *create_simple_data(const char *p1, const char *p2, const char *p3)
{
    cJSON *data = cJSON_CreateObject();
    if (p1)
        cJSON_AddStringToObject(data, "param1", p1);
    if (p2)
        cJSON_AddStringToObject(data, "param2", p2);
    if (p3)
        cJSON_AddStringToObject(data, "param3", p3);
    return data;
}

void publish_display_command_raw(const char *json_str)
{
    int ret = mosquitto_publish(s_mqtt_client.mosq, NULL, DISPLAY_TOPIC, strlen(json_str), json_str, 0, false);
    if (ret != MOSQ_ERR_SUCCESS)
    {
        fprintf(stderr, "发布失败: %s\n", mosquitto_strerror(ret));
        printf("[DEBUG] publish_display_command_raw failed, json_str=%s\n", json_str);
    }
}

// 发布 ASR 消息到远程监控服务器 (用户问题)
// text: ASR 识别文本
// isEnd: 是否为最终结果
// cmdId: 命令 ID
void publish_asr_to_remote(const char *text, bool isEnd, const char *cmdId)
{
    if (s_mqtt_client.remote_mosq == NULL)
    {
        fprintf(stderr, "[ASR] 远程 MQTT 客户端未连接\n");
        return;
    }

    // 获取当前时间戳（毫秒）
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    long long timestamp = (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;

    // 构建 JSON 消息
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "text", text);
    cJSON_AddBoolToObject(root, "isEnd", isEnd);
    cJSON_AddStringToObject(root, "cmdId", cmdId);
    cJSON_AddNumberToObject(root, "timestamp", timestamp);

    char *json_str = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);

    // 发布到远程服务器
    int ret = mosquitto_publish(s_mqtt_client.remote_mosq, NULL, REMOTE_MQTT_TOPIC_ASR,
                                 strlen(json_str), json_str, 0, false);
    if (ret != MOSQ_ERR_SUCCESS)
    {
        fprintf(stderr, "[ASR] 远程发布失败: %s\n", mosquitto_strerror(ret));
    }
    else
    {
        printf("[ASR] 发布到远程: %s\n", json_str);
    }

    free(json_str);
}

// 发布 Reply 消息到远程监控服务器 (小智回复)
// text: 回复文本
// isEnd: 是否为最终结果
// cmdId: 命令 ID
void publish_reply_to_remote(const char *text, bool isEnd, const char *cmdId)
{
    if (s_mqtt_client.remote_mosq == NULL)
    {
        fprintf(stderr, "[REPLY] 远程 MQTT 客户端未连接\n");
        return;
    }

    // 获取当前时间戳（毫秒）
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    long long timestamp = (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;

    // 构建 JSON 消息
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "text", text);
    cJSON_AddBoolToObject(root, "isEnd", isEnd);
    cJSON_AddStringToObject(root, "cmdId", cmdId);
    cJSON_AddNumberToObject(root, "timestamp", timestamp);

    char *json_str = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);

    // 发布到远程服务器
    int ret = mosquitto_publish(s_mqtt_client.remote_mosq, NULL, REMOTE_MQTT_TOPIC_REPLY,
                                 strlen(json_str), json_str, 0, false);
    if (ret != MOSQ_ERR_SUCCESS)
    {
        fprintf(stderr, "[REPLY] 远程发布失败: %s\n", mosquitto_strerror(ret));
    }
    else
    {
        printf("[REPLY] 发布到远程: %s\n", json_str);
    }

    free(json_str);
}

int home_weather_update(void *weather)
{
    if (!weather)
        return -1;

    cJSON *w = (cJSON *)weather;
    mqtt_gui_client_t *mc = &s_mqtt_client;
    cJSON *temp = cJSON_GetObjectItem(w, "temperature");
    cJSON *hum = cJSON_GetObjectItem(w, "humidity");
    cJSON *condition = cJSON_GetObjectItem(w, "weather");
    cJSON *aqi = cJSON_GetObjectItem(w, "air_quality");
    cJSON *code = cJSON_GetObjectItem(w, "weather_code");

    if (temp)
        mc->weather.temp = atoi(cJSON_GetStringValue(temp));
    if (hum)
        mc->weather.humidity = atoi(cJSON_GetStringValue(hum));
    if (condition)
        strncpy(mc->weather.condition, cJSON_GetStringValue(condition), sizeof(mc->weather.condition) - 1);
    if (aqi)
        mc->weather.aqi = atoi(cJSON_GetStringValue(aqi));
    if (code)
        mc->weather.code = atoi(cJSON_GetStringValue(code));

    return 0;
}

void publish_home_update(void)
{
    mqtt_gui_client_t *mc = &s_mqtt_client;
    HomeData *h = &s_mqtt_client.home_data;

    h->nearlink = NULL;
    h->bluetooth = NULL;
    h->platform = NULL;
    h->signal = NULL;
    h->wifi = NULL;
    h->soc = NULL;
    h->charge = NULL;
    h->temp = &mc->weather.temp;
    h->location = NULL;
    h->weather_desc = mc->weather.condition;
    h->icon_code = &mc->weather.code;
    h->aqi = &mc->weather.aqi;
    h->humidity = &mc->weather.humidity;

    char *json_home = build_display_json("update", "home", create_home_data_struct(*h));
    publish_display_command_raw(json_home);
    free(json_home);
}

void publish_home_switch(void)
{
    mqtt_gui_client_t *mc = &s_mqtt_client;
    HomeData *h = &s_mqtt_client.home_data;

    h->nearlink = NULL;
    h->bluetooth = NULL;
    h->platform = NULL;
    h->signal = NULL;
    h->wifi = NULL;
    h->soc = NULL;
    h->charge = NULL;
    h->temp = &mc->weather.temp;
    h->location = NULL;
    h->weather_desc = mc->weather.condition;
    h->icon_code = &mc->weather.code;
    h->aqi = &mc->weather.aqi;
    h->humidity = &mc->weather.humidity;

    char *json_home = build_display_json("switch", "home", create_home_data_struct(*h));
    publish_display_command_raw(json_home);
    free(json_home);

    set_display_state(DIS_HOME);
}

void publish_dialogue_switch(DialogueData *data)
{
    char *json_dialogue = build_display_json("switch", "dialogue", create_dialogue_data_struct(*data));
    publish_display_command_raw(json_dialogue);
    free(json_dialogue);

    set_display_state(DIS_DIALOGUE);
}

void publish_dialogue_update(DialogueData *data)
{
    char *json_dialogue = build_display_json("update", "dialogue", create_dialogue_data_struct(*data));
    publish_display_command_raw(json_dialogue);
    free(json_dialogue);
}

void publish_call_switch(CallData *data)
{
    char *json_call = build_display_json("switch", "call", create_call_data_struct(*data));
    publish_display_command_raw(json_call);
    free(json_call);

    set_display_state(DIS_CALL);
}

void publish_call_update(CallData *data)
{
    char *json_call = build_display_json("update", "call", create_call_data_struct(*data));
    publish_display_command_raw(json_call);
    free(json_call);
}

void publish_sms_switch(SmsData *data)
{
    char *json_sms = build_display_json("switch", "sms", create_sms_data_struct(*data));
    publish_display_command_raw(json_sms);
    free(json_sms);

    set_display_state(DIS_SMS);
}

void publish_sms_update(SmsData *data)
{
    char *json_sms = build_display_json("update", "sms", create_sms_data_struct(*data));
    publish_display_command_raw(json_sms);
    free(json_sms);
}

void publish_ebs_switch(EbsData *data)
{
    cJSON *json_data = cJSON_CreateObject();
    if (data->ebmid)
        cJSON_AddStringToObject(json_data, "ebmid", data->ebmid);
    if (data->type)
        cJSON_AddStringToObject(json_data, "type", data->type);
    if (data->level)
        cJSON_AddStringToObject(json_data, "level", data->level);

    char *json_ebs = build_display_json("switch", "ebs", json_data);
    publish_display_command_raw(json_ebs);
    free(json_ebs);

    set_display_state(DIS_EBS);
}

void publish_elderly_switch(ElderlyData *data)
{
    char *json_elderly = build_display_json("switch", "elderly", create_simple_data(data->param1, data->param2, data->param3));
    publish_display_command_raw(json_elderly);
    free(json_elderly);

    set_display_state(DIS_ELDERLY);
}

static time_t music_start_time = 0;

void publish_music_switch(MusicData *data)
{
    music_start_time = 0;
    char *json_music = build_display_json("switch", "music", create_music_data_struct(*data));
    publish_display_command_raw(json_music);
    free(json_music);

    set_display_state(DIS_MUSIC);
}

void publish_music_update(MusicData *data)
{
    if (data == NULL)
    {
        char music_time_str[6];
        time_t current_time = time(NULL);

        if (music_start_time == 0)
        {
            music_start_time = current_time;
        }

        double elapsed_time = difftime(current_time, music_start_time);
        seconds_to_mmss((int)elapsed_time, music_time_str);

        MusicData m = {
            .title = NULL,
            .volume = NULL,
            .start = music_time_str,
            .time = NULL
        };
        char *json_music = build_display_json("update", "music", create_music_data_struct(m));
        publish_display_command_raw(json_music);
        free(json_music);
    }
    else
    {
        char *json_music = build_display_json("update", "music", create_music_data_struct(*data));
        publish_display_command_raw(json_music);
        free(json_music);
    }
}

void publish_fm_switch(FmData *data)
{
    char *json_fm = build_display_json("switch", "fm", create_fm_data_struct(*data));
    publish_display_command_raw(json_fm);
    free(json_fm);

    set_display_state(DIS_FM);
}

void publish_fm_update(FmData *data)
{
    char *json_fm = build_display_json("update", "fm", create_fm_data_struct(*data));
    publish_display_command_raw(json_fm);
    free(json_fm);
}

void publish_icon_switch(IconData *data)
{
    char *json_icon = build_display_json("switch", "icon", create_icon_data_struct(*data));
    publish_display_command_raw(json_icon);
    free(json_icon);

    set_display_state(DIS_ICON);
}

void publish_icon_update(IconData *data)
{
    char *json_icon = build_display_json("update", "icon", create_icon_data_struct(*data));
    publish_display_command_raw(json_icon);
    free(json_icon);
}

void publish_qrcode_switch(QrcodeData *data)
{
    char *json_qrcode = build_display_json("switch", "qrcode", create_qrcode_data_struct(*data));
    publish_display_command_raw(json_qrcode);
    free(json_qrcode);

    set_display_state(DIS_QRCODE);
}

void publish_qrcode_update(QrcodeData *data)
{
    char *json_qrcode = build_display_json("update", "qrcode", create_qrcode_data_struct(*data));
    publish_display_command_raw(json_qrcode);
    free(json_qrcode);
}

void publish_upgrade_switch(UpgradeData *data)
{
    char *json_upgrade = build_display_json("switch", "upgrade", create_upgrade_data_struct(*data));
    publish_display_command_raw(json_upgrade);
    free(json_upgrade);

    set_display_state(DIS_UPGRADE);
}

void publish_upgrade_update(UpgradeData *data)
{
    char *json_upgrade = build_display_json("update", "upgrade", create_upgrade_data_struct(*data));
    publish_display_command_raw(json_upgrade);
    free(json_upgrade);
}

void seconds_to_mmss(int seconds, char *output)
{
    if (seconds < 0)
    {
        seconds = 0;
    }
    int minutes = seconds / 60;
    int secs = seconds % 60;
    sprintf(output, "%02d:%02d", minutes, secs);
}

void *mqtt_gui_init(void *param)
{
    os_sem_t *sem = (os_sem_t *)param;
    if (sem) {
        os_sem_post(sem);
    }
    mosquitto_lib_init();

    // 初始化本地 MQTT 客户端
    s_mqtt_client.mosq = mosquitto_new("ui_controller", true, &s_mqtt_client);
    if (!s_mqtt_client.mosq)
    {
        printf("创建 MQTT 客户端失败\n");
        return (void *)1;
    }

    mosquitto_message_callback_set(s_mqtt_client.mosq, on_message_gui);

    if (mosquitto_connect(s_mqtt_client.mosq, MQTT_HOST, MQTT_PORT, KEEP_ALIVE) != MOSQ_ERR_SUCCESS)
    {
        printf("连接失败\n");
        return (void *)1;
    }

    mosquitto_subscribe(s_mqtt_client.mosq, NULL, RESPONSE_TOPIC, 0);
    mosquitto_loop_start(s_mqtt_client.mosq);

    // 初始化远程监控 MQTT 客户端
    s_mqtt_client.remote_mosq = mosquitto_new("remote_monitor", true, &s_mqtt_client);
    if (s_mqtt_client.remote_mosq)
    {
        if (mosquitto_connect(s_mqtt_client.remote_mosq, REMOTE_MQTT_HOST, REMOTE_MQTT_PORT, KEEP_ALIVE) == MOSQ_ERR_SUCCESS)
        {
            mosquitto_loop_start(s_mqtt_client.remote_mosq);
            printf("[ASR] 远程监控 MQTT 已连接: %s:%d\n", REMOTE_MQTT_HOST, REMOTE_MQTT_PORT);
        }
        else
        {
            printf("[ASR] 远程监控 MQTT 连接失败: %s:%d\n", REMOTE_MQTT_HOST, REMOTE_MQTT_PORT);
            mosquitto_destroy(s_mqtt_client.remote_mosq);
            s_mqtt_client.remote_mosq = NULL;
        }
    }

    // 测试：发送一条消息到屏幕
    printf("[DEBUG] 发送测试消息到屏幕\n");
    DialogueData test_dialogue = {
        .status = "测试",
        .emotion = "happy",
        .message = "Hello, 这是测试消息!",
        .role = "assistant"
    };
    publish_dialogue_switch(&test_dialogue);
    printf("[DEBUG] 测试消息已发送\n");

    return NULL;
}

void mqtt_gui_cleanup(void)
{
    // 清理本地 MQTT 客户端
    if (s_mqtt_client.mosq)
    {
        mosquitto_loop_stop(s_mqtt_client.mosq, true);
        mosquitto_destroy(s_mqtt_client.mosq);
        s_mqtt_client.mosq = NULL;
    }

    // 清理远程监控 MQTT 客户端
    if (s_mqtt_client.remote_mosq)
    {
        mosquitto_loop_stop(s_mqtt_client.remote_mosq, true);
        mosquitto_destroy(s_mqtt_client.remote_mosq);
        s_mqtt_client.remote_mosq = NULL;
    }

    mosquitto_lib_cleanup();
}