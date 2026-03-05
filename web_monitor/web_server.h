#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 启动Web服务器
 * @return 0 成功, -1 失败
 */
int web_server_start(void);

/**
 * @brief 设置静态文件根目录
 * @param path 根目录路径
 */
void web_server_set_root(const char *path);

/**
 * @brief 更新设备状态
 * @param state 设备状态字符串 (如 "idle", "listening", "speaking")
 */
void web_server_update_device_state(const char *state);

/**
 * @brief 更新MQTT状态
 * @param status 状态字符串 (如 "connected", "disconnected")
 * @param host MQTT服务器地址
 * @param port MQTT服务器端口
 * @param connected 是否已连接 (1=已连接, 0=未连接)
 */
void web_server_update_mqtt_status(const char *status, const char *host, int port, int connected);

/**
 * @brief 添加对话记录
 * @param role 角色 ("user" 或 "assistant")
 * @param text 对话文本
 */
void web_server_add_dialogue(const char *role, const char *text);

/**
 * @brief 添加日志记录
 * @param log_line 日志行
 */
void web_server_add_log(const char *log_line);

#ifdef __cplusplus
}
#endif

#endif // WEB_SERVER_H