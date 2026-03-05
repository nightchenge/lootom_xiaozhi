// SPDX-License-Identifier: GPL-3.0-only
/*
 * 轻量级 Web 服务器 - 用于设备状态监控
 * 支持功能：
 *   - 设备状态监控
 *   - 日志查看
 *   - 对话记录
 *   - MQTT状态
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdbool.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <time.h>
#include <errno.h>
#include <signal.h>
#include "web_server.h"
#include "cJSON.h"

#define WEB_PORT 8080
#define MAX_CONNECTIONS 10
#define BUFFER_SIZE 8192
#define LOG_MAX_LINES 100
#define DIALOGUE_MAX_RECORDS 50

// 全局状态结构
static struct {
    char device_state[32];
    char mqtt_status[32];
    char mqtt_host[64];
    int mqtt_port;
    int mqtt_connected;
    time_t start_time;
    pthread_mutex_t mutex;
    volatile int running;
} g_web_status = {
    .device_state = "idle",
    .mqtt_status = "disconnected",
    .mqtt_host = "localhost",
    .mqtt_port = 1883,
    .mqtt_connected = 0,
    .start_time = 0,
    .mutex = PTHREAD_MUTEX_INITIALIZER,
    .running = 1
};

// 对话记录
typedef struct {
    char role[16];      // "user" or "assistant"
    char text[512];
    time_t timestamp;
} DialogueRecord;

static DialogueRecord g_dialogue_records[DIALOGUE_MAX_RECORDS];
static int g_dialogue_count = 0;
static pthread_mutex_t g_dialogue_mutex = PTHREAD_MUTEX_INITIALIZER;

// 日志缓冲
static char *g_log_buffer = NULL;
static int g_log_buffer_size = 0;
static pthread_mutex_t g_log_mutex = PTHREAD_MUTEX_INITIALIZER;

// 静态文件根目录
static char g_web_root[256] = "/var/www/html";

// 文件扩展名到MIME类型的映射
static const char *get_mime_type(const char *path) {
    const char *ext = strrchr(path, '.');
    if (!ext) return "application/octet-stream";

    struct { const char *ext; const char *type; } types[] = {
        {".html", "text/html; charset=utf-8"},
        {".htm",  "text/html; charset=utf-8"},
        {".css",  "text/css; charset=utf-8"},
        {".js",   "application/javascript; charset=utf-8"},
        {".json", "application/json; charset=utf-8"},
        {".png",  "image/png"},
        {".jpg",  "image/jpeg"},
        {".jpeg", "image/jpeg"},
        {".gif",  "image/gif"},
        {".ico",  "image/x-icon"},
        {".svg",  "image/svg+xml"},
        {NULL, NULL}
    };

    for (int i = 0; types[i].ext; i++) {
        if (strcasecmp(ext, types[i].ext) == 0) {
            return types[i].type;
        }
    }
    return "application/octet-stream";
}

// 发送HTTP响应
static void send_response(int client_fd, int status, const char *status_text,
                          const char *content_type, const char *body, size_t body_len) {
    char header[512];
    int header_len = snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Connection: close\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "\r\n",
        status, status_text, content_type, body_len);

    send(client_fd, header, header_len, 0);
    if (body && body_len > 0) {
        send(client_fd, body, body_len, 0);
    }
}

// 发送JSON响应
static void send_json_response(int client_fd, cJSON *json) {
    char *json_str = cJSON_Print(json);
    send_response(client_fd, 200, "OK", "application/json; charset=utf-8", json_str, strlen(json_str));
    free(json_str);
    cJSON_Delete(json);
}

// API: 获取设备状态
static void api_get_status(int client_fd) {
    pthread_mutex_lock(&g_web_status.mutex);

    time_t now = time(NULL);
    int uptime = (int)difftime(now, g_web_status.start_time);

    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "device_state", g_web_status.device_state);
    cJSON_AddNumberToObject(root, "uptime", uptime);

    cJSON *mqtt = cJSON_CreateObject();
    cJSON_AddStringToObject(mqtt, "status", g_web_status.mqtt_status);
    cJSON_AddStringToObject(mqtt, "host", g_web_status.mqtt_host);
    cJSON_AddNumberToObject(mqtt, "port", g_web_status.mqtt_port);
    cJSON_AddBoolToObject(mqtt, "connected", g_web_status.mqtt_connected);
    cJSON_AddItemToObject(root, "mqtt", mqtt);

    cJSON_AddNumberToObject(root, "dialogue_count", g_dialogue_count);
    cJSON_AddNumberToObject(root, "timestamp", (long long)now * 1000);

    pthread_mutex_unlock(&g_web_status.mutex);

    send_json_response(client_fd, root);
}

// API: 获取对话记录
static void api_get_dialogues(int client_fd) {
    pthread_mutex_lock(&g_dialogue_mutex);

    cJSON *root = cJSON_CreateObject();
    cJSON *dialogues = cJSON_CreateArray();

    for (int i = 0; i < g_dialogue_count; i++) {
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "role", g_dialogue_records[i].role);
        cJSON_AddStringToObject(item, "text", g_dialogue_records[i].text);
        cJSON_AddNumberToObject(item, "timestamp", (long long)g_dialogue_records[i].timestamp * 1000);
        cJSON_AddItemToArray(dialogues, item);
    }

    cJSON_AddItemToObject(root, "dialogues", dialogues);
    cJSON_AddNumberToObject(root, "count", g_dialogue_count);

    pthread_mutex_unlock(&g_dialogue_mutex);

    send_json_response(client_fd, root);
}

// API: 获取日志
static void api_get_logs(int client_fd, int lines) {
    pthread_mutex_lock(&g_log_mutex);

    cJSON *root = cJSON_CreateObject();
    cJSON *logs = cJSON_CreateArray();

    if (g_log_buffer) {
        // 按行分割日志
        char *buffer = strdup(g_log_buffer);
        char *saveptr;
        char *line = strtok_r(buffer, "\n", &saveptr);
        int total = 0;

        // 先计算总行数
        char *p = g_log_buffer;
        while (*p) {
            if (*p == '\n') total++;
            p++;
        }

        // 跳过前面的行
        int skip = total - lines;
        if (skip < 0) skip = 0;

        int idx = 0;
        while (line) {
            if (idx >= skip) {
                cJSON_AddItemToArray(logs, cJSON_CreateString(line));
            }
            idx++;
            line = strtok_r(NULL, "\n", &saveptr);
        }
        free(buffer);
    }

    cJSON_AddItemToObject(root, "logs", logs);
    cJSON_AddNumberToObject(root, "count", cJSON_GetArraySize(logs));

    pthread_mutex_unlock(&g_log_mutex);

    send_json_response(client_fd, root);
}

// API: 清空对话记录
static void api_clear_dialogues(int client_fd) {
    pthread_mutex_lock(&g_dialogue_mutex);
    g_dialogue_count = 0;
    pthread_mutex_unlock(&g_dialogue_mutex);

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "success", true);
    cJSON_AddStringToObject(root, "message", "Dialogues cleared");
    send_json_response(client_fd, root);
}

// API: 添加对话记录 (POST)
static void api_add_dialogue(int client_fd, const char *body) {
    cJSON *json = cJSON_Parse(body);
    if (!json) {
        cJSON *err = cJSON_CreateObject();
        cJSON_AddBoolToObject(err, "success", false);
        cJSON_AddStringToObject(err, "error", "Invalid JSON");
        send_json_response(client_fd, err);
        return;
    }

    cJSON *role = cJSON_GetObjectItem(json, "role");
    cJSON *text = cJSON_GetObjectItem(json, "text");

    if (!role || !text) {
        cJSON_Delete(json);
        cJSON *err = cJSON_CreateObject();
        cJSON_AddBoolToObject(err, "success", false);
        cJSON_AddStringToObject(err, "error", "Missing role or text");
        send_json_response(client_fd, err);
        return;
    }

    web_server_add_dialogue(role->valuestring, text->valuestring);
    cJSON_Delete(json);

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "success", true);
    send_json_response(client_fd, root);
}

// API: 更新设备状态 (POST)
static void api_update_status(int client_fd, const char *body) {
    cJSON *json = cJSON_Parse(body);
    if (!json) {
        cJSON *err = cJSON_CreateObject();
        cJSON_AddBoolToObject(err, "success", false);
        cJSON_AddStringToObject(err, "error", "Invalid JSON");
        send_json_response(client_fd, err);
        return;
    }

    cJSON *device_state = cJSON_GetObjectItem(json, "device_state");
    cJSON *mqtt_status = cJSON_GetObjectItem(json, "mqtt_status");
    cJSON *mqtt_host = cJSON_GetObjectItem(json, "mqtt_host");
    cJSON *mqtt_port = cJSON_GetObjectItem(json, "mqtt_port");
    cJSON *mqtt_connected = cJSON_GetObjectItem(json, "mqtt_connected");

    pthread_mutex_lock(&g_web_status.mutex);
    if (device_state) {
        strncpy(g_web_status.device_state, device_state->valuestring, sizeof(g_web_status.device_state) - 1);
    }
    if (mqtt_status) {
        strncpy(g_web_status.mqtt_status, mqtt_status->valuestring, sizeof(g_web_status.mqtt_status) - 1);
    }
    if (mqtt_host) {
        strncpy(g_web_status.mqtt_host, mqtt_host->valuestring, sizeof(g_web_status.mqtt_host) - 1);
    }
    if (mqtt_port) {
        g_web_status.mqtt_port = mqtt_port->valueint;
    }
    if (mqtt_connected) {
        g_web_status.mqtt_connected = mqtt_connected->valueint;
    }
    pthread_mutex_unlock(&g_web_status.mutex);

    cJSON_Delete(json);

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "success", true);
    send_json_response(client_fd, root);
}

// 提供静态文件
static void serve_static_file(int client_fd, const char *path) {
    // 默认文件
    if (strcmp(path, "/") == 0) {
        path = "/index.html";
    }

    // 构建文件路径
    char full_path[512];
    snprintf(full_path, sizeof(full_path), "%s%s", g_web_root, path);

    // 安全检查：防止目录遍历
    if (strstr(full_path, "..")) {
        send_response(client_fd, 403, "Forbidden", "text/plain", "Forbidden", 9);
        return;
    }

    // 打开文件
    int file_fd = open(full_path, O_RDONLY);
    if (file_fd < 0) {
        send_response(client_fd, 404, "Not Found", "text/plain", "Not Found", 9);
        return;
    }

    // 获取文件大小
    struct stat st;
    if (fstat(file_fd, &st) < 0) {
        close(file_fd);
        send_response(client_fd, 500, "Internal Server Error", "text/plain", "Error", 5);
        return;
    }

    // 发送响应头
    const char *mime = get_mime_type(full_path);
    char header[512];
    int header_len = snprintf(header, sizeof(header),
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %ld\r\n"
        "Connection: close\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "\r\n",
        mime, st.st_size);

    send(client_fd, header, header_len, 0);

    // 发送文件内容
    char buffer[BUFFER_SIZE];
    ssize_t bytes_read;
    while ((bytes_read = read(file_fd, buffer, sizeof(buffer))) > 0) {
        send(client_fd, buffer, bytes_read, 0);
    }

    close(file_fd);
}

// 处理HTTP请求
static void handle_request(int client_fd, const char *method, const char *path, const char *query, const char *body) {
    printf("[WEB] %s %s\n", method, path);

    // GET 请求
    if (strcmp(method, "GET") == 0) {
        if (strcmp(path, "/api/status") == 0) {
            api_get_status(client_fd);
        } else if (strcmp(path, "/api/dialogues") == 0) {
            api_get_dialogues(client_fd);
        } else if (strncmp(path, "/api/logs", 9) == 0) {
            int lines = 50;  // 默认50行
            if (query) {
                char *lines_param = strstr(query, "lines=");
                if (lines_param) {
                    lines = atoi(lines_param + 6);
                    if (lines <= 0) lines = 50;
                    if (lines > LOG_MAX_LINES) lines = LOG_MAX_LINES;
                }
            }
            api_get_logs(client_fd, lines);
        } else {
            serve_static_file(client_fd, path);
        }
    }
    // POST 请求
    else if (strcmp(method, "POST") == 0) {
        if (strcmp(path, "/api/dialogues") == 0) {
            api_add_dialogue(client_fd, body);
        } else if (strcmp(path, "/api/dialogues/clear") == 0) {
            api_clear_dialogues(client_fd);
        } else if (strcmp(path, "/api/status") == 0) {
            api_update_status(client_fd, body);
        } else {
            send_response(client_fd, 404, "Not Found", "text/plain", "Not Found", 9);
        }
    }
    else {
        send_response(client_fd, 405, "Method Not Allowed", "text/plain", "Method Not Allowed", 18);
    }
}

// 解析HTTP请求
static void parse_request(int client_fd, const char *request, ssize_t request_len) {
    char method[16] = {0};
    char path[256] = {0};
    char query[256] = {0};
    char version[16] = {0};

    // 解析请求行
    sscanf(request, "%15s %255s %15s", method, path, version);

    // 分离查询字符串
    char *query_start = strchr(path, '?');
    if (query_start) {
        *query_start = '\0';
        strncpy(query, query_start + 1, sizeof(query) - 1);
    }

    // 查找请求体
    const char *body = NULL;
    const char *body_start = strstr(request, "\r\n\r\n");
    if (body_start) {
        body = body_start + 4;
    }

    handle_request(client_fd, method, path, query[0] ? query : NULL, body);
}

// 客户端处理线程
static void *client_handler(void *arg) {
    int client_fd = *(int *)arg;
    free(arg);

    char buffer[BUFFER_SIZE];
    ssize_t bytes_received = recv(client_fd, buffer, sizeof(buffer) - 1, 0);

    if (bytes_received > 0) {
        buffer[bytes_received] = '\0';
        parse_request(client_fd, buffer, bytes_received);
    }

    close(client_fd);
    return NULL;
}

// 信号处理
static void signal_handler(int sig) {
    if (sig == SIGINT || sig == SIGTERM) {
        printf("\n[WEB] Received signal %d, shutting down...\n", sig);
        g_web_status.running = 0;
    }
}

// Web服务器主线程
static void *web_server_thread(void *arg) {
    int server_fd, client_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);

    // 设置信号处理
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // 创建socket
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("[WEB] Socket creation failed");
        return NULL;
    }

    // 设置socket选项
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // 绑定地址
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(WEB_PORT);

    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("[WEB] Bind failed");
        close(server_fd);
        return NULL;
    }

    // 监听
    if (listen(server_fd, MAX_CONNECTIONS) < 0) {
        perror("[WEB] Listen failed");
        close(server_fd);
        return NULL;
    }

    printf("[WEB] Server started on port %d\n", WEB_PORT);
    printf("[WEB] Web root: %s\n", g_web_root);
    printf("[WEB] Access: http://<device-ip>:%d/\n", WEB_PORT);
    g_web_status.start_time = time(NULL);

    // 接受连接
    while (g_web_status.running) {
        client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
        if (client_fd < 0) {
            if (errno == EINTR) continue;
            perror("[WEB] Accept failed");
            continue;
        }

        // 创建线程处理请求
        int *client_fd_ptr = malloc(sizeof(int));
        *client_fd_ptr = client_fd;

        pthread_t thread;
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);

        if (pthread_create(&thread, &attr, client_handler, client_fd_ptr) != 0) {
            perror("[WEB] Thread creation failed");
            close(client_fd);
            free(client_fd_ptr);
        }

        pthread_attr_destroy(&attr);
    }

    close(server_fd);
    printf("[WEB] Server stopped\n");
    return NULL;
}

// ========== 公共接口实现 ==========

void web_server_update_device_state(const char *state) {
    pthread_mutex_lock(&g_web_status.mutex);
    strncpy(g_web_status.device_state, state, sizeof(g_web_status.device_state) - 1);
    pthread_mutex_unlock(&g_web_status.mutex);
}

void web_server_update_mqtt_status(const char *status, const char *host, int port, int connected) {
    pthread_mutex_lock(&g_web_status.mutex);
    strncpy(g_web_status.mqtt_status, status, sizeof(g_web_status.mqtt_status) - 1);
    if (host) strncpy(g_web_status.mqtt_host, host, sizeof(g_web_status.mqtt_host) - 1);
    g_web_status.mqtt_port = port;
    g_web_status.mqtt_connected = connected;
    pthread_mutex_unlock(&g_web_status.mutex);
}

void web_server_add_dialogue(const char *role, const char *text) {
    pthread_mutex_lock(&g_dialogue_mutex);

    // 如果满了，移除最早的记录
    if (g_dialogue_count >= DIALOGUE_MAX_RECORDS) {
        memmove(&g_dialogue_records[0], &g_dialogue_records[1],
                sizeof(DialogueRecord) * (DIALOGUE_MAX_RECORDS - 1));
        g_dialogue_count--;
    }

    // 添加新记录
    DialogueRecord *record = &g_dialogue_records[g_dialogue_count++];
    strncpy(record->role, role, sizeof(record->role) - 1);
    strncpy(record->text, text, sizeof(record->text) - 1);
    record->timestamp = time(NULL);

    pthread_mutex_unlock(&g_dialogue_mutex);
}

void web_server_add_log(const char *log_line) {
    pthread_mutex_lock(&g_log_mutex);

    size_t line_len = strlen(log_line);
    size_t new_size = g_log_buffer_size + line_len + 2;

    // 限制日志缓冲区大小 (约 64KB)
    #define MAX_LOG_BUFFER_SIZE (64 * 1024)
    if (new_size > MAX_LOG_BUFFER_SIZE) {
        // 移除旧日志
        size_t remove = new_size - MAX_LOG_BUFFER_SIZE;
        if (g_log_buffer && remove < (size_t)g_log_buffer_size) {
            memmove(g_log_buffer, g_log_buffer + remove, g_log_buffer_size - remove);
            g_log_buffer_size -= remove;
            new_size = g_log_buffer_size + line_len + 2;
        }
    }

    char *new_buffer = realloc(g_log_buffer, new_size);
    if (new_buffer) {
        g_log_buffer = new_buffer;
        strcpy(g_log_buffer + g_log_buffer_size, log_line);
        g_log_buffer_size += line_len;
        if (log_line[line_len - 1] != '\n') {
            g_log_buffer[g_log_buffer_size++] = '\n';
        }
        g_log_buffer[g_log_buffer_size] = '\0';
    }

    pthread_mutex_unlock(&g_log_mutex);
}

void web_server_set_root(const char *path) {
    strncpy(g_web_root, path, sizeof(g_web_root) - 1);
}

int web_server_start(void) {
    pthread_t thread;
    if (pthread_create(&thread, NULL, web_server_thread, NULL) != 0) {
        perror("[WEB] Failed to start web server thread");
        return -1;
    }
    pthread_detach(thread);
    printf("[WEB] Web server thread started\n");
    return 0;
}