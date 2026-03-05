// SPDX-License-Identifier: GPL-3.0-only
/*
 * Copyright (c) 2008-2023 100askTeam : Dongshan WEI <weidongshan@100ask.net>
 * Discourse:  https://forums.100ask.net
 */

/*  Copyright (C) 2008-2023 深圳百问网科技有限公司
 *  All rights reserved
 *
 * 串口监控程序 - 监控 /dev/ttyS2，根据串口指令控制 control_center 和 sound_app
 *
 * 协议格式: 9字节固定格式
 *   \x49\x00\x01\x00\x05\x10\x02\x01\xXX
 *   最后一个字节区分指令:
 *     0x01: 打开 control_center
 *     0x02: 关闭 control_center
 *     0x03: 打开 sound_app
 *     0x04: 关闭 sound_app
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <signal.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>

#define SERIAL_DEVICE   "/dev/ttyS2"
#define SERIAL_BAUDRATE 115200

// 串口协议常量
#define FRAME_TIMEOUT_MS  50   // 帧结束超时时间(毫秒)

// 指令定义
typedef enum {
    CMD_OPEN_CONTROL_CENTER  = 0x01,
    CMD_CLOSE_CONTROL_CENTER = 0x02,
    CMD_OPEN_SOUND_APP       = 0x03,
    CMD_CLOSE_SOUND_APP      = 0x04,
} SerialCommand;

// 程序路径(通过命令行参数设置)
static const char *g_control_center_path = NULL;
static const char *g_sound_app_path = NULL;

// 默认路径
#define DEFAULT_CONTROL_CENTER_PATH  "/root/control_center"
#define DEFAULT_SOUND_APP_PATH       "/root/sound_app"

// MQTT 配置
#define MQTT_HOST     "localhost"
#define MQTT_PORT     "1883"
#define MQTT_TOPIC    "ui/display"

// 全局变量
static int g_serial_fd = -1;
static int g_control_center_pid = -1;
static int g_sound_app_pid = -1;
static volatile int g_running = 1;

// 信号处理函数
static void signal_handler(int sig)
{
    if (sig == SIGINT || sig == SIGTERM) {
        printf("\nReceived signal %d, exiting...\n", sig);
        g_running = 0;
    }
}

// 配置串口
static int configure_serial(int fd, int baudrate)
{
    struct termios options;

    if (tcgetattr(fd, &options) != 0) {
        perror("tcgetattr failed");
        return -1;
    }

    // 设置波特率
    speed_t speed;
    switch (baudrate) {
        case 9600:   speed = B9600; break;
        case 19200:  speed = B19200; break;
        case 38400:  speed = B38400; break;
        case 57600:  speed = B57600; break;
        case 115200: speed = B115200; break;
        default:     speed = B115200; break;
    }

    cfsetispeed(&options, speed);
    cfsetospeed(&options, speed);

    // 8N1 配置
    options.c_cflag &= ~PARENB;    // 无校验
    options.c_cflag &= ~CSTOPB;    // 1位停止位
    options.c_cflag &= ~CSIZE;     // 清除数据位设置
    options.c_cflag |= CS8;        // 8位数据位

    // 启用接收，忽略控制线
    options.c_cflag |= (CLOCAL | CREAD);

    // 原始输入模式
    options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);

    // 原始输出模式
    options.c_oflag &= ~OPOST;

    // 禁用软件流控
    options.c_iflag &= ~(IXON | IXOFF | IXANY);

    // 设置超时: VTIME=0, VMIN=1 表示阻塞读取直到收到1个字节
    options.c_cc[VTIME] = 1;  // 0.1秒超时
    options.c_cc[VMIN]  = 0;

    // 应用设置
    if (tcsetattr(fd, TCSANOW, &options) != 0) {
        perror("tcsetattr failed");
        return -1;
    }

    // 清空缓冲区
    tcflush(fd, TCIOFLUSH);

    return 0;
}

// 启动程序
static int start_program(const char *path, const char *name, int *pid)
{
    if (*pid > 0) {
        // 检查进程是否还在运行
        if (kill(*pid, 0) == 0) {
            printf("%s already running (pid=%d)\n", name, *pid);
            return 0;
        }
    }

    pid_t child = fork();
    if (child < 0) {
        perror("fork failed");
        return -1;
    }

    if (child == 0) {
        // 子进程
        execl(path, name, NULL);
        perror("execl failed");
        exit(1);
    }

    // 父进程
    *pid = child;
    printf("Started %s (pid=%d)\n", name, *pid);
    return 0;
}

// 停止程序
static int stop_program(const char *name, int *pid)
{
    if (*pid <= 0) {
        printf("%s is not running\n", name);
        return 0;
    }

    // 检查进程是否存在
    if (kill(*pid, 0) != 0) {
        printf("%s is not running\n", name);
        *pid = -1;
        return 0;
    }

    // 发送 SIGTERM
    if (kill(*pid, SIGTERM) != 0) {
        perror("kill SIGTERM failed");
        return -1;
    }

    // 等待进程退出
    int status;
    int retries = 10;
    while (retries-- > 0) {
        pid_t result = waitpid(*pid, &status, WNOHANG);
        if (result == *pid) {
            printf("Stopped %s (pid=%d)\n", name, *pid);
            *pid = -1;
            return 0;
        }
        usleep(100000);  // 100ms
    }

    // 如果还没退出，强制杀死
    printf("%s did not exit gracefully, sending SIGKILL\n", name);
    kill(*pid, SIGKILL);
    waitpid(*pid, &status, 0);
    *pid = -1;

    return 0;
}

// 发送 MQTT 消息
static void mqtt_publish(const char *message)
{
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "mosquitto_pub -h %s -p %s -t %s -m '%s'",
             MQTT_HOST, MQTT_PORT, MQTT_TOPIC, message);
    printf("MQTT publish: %s\n", message);
    int ret = system(cmd);
    if (ret != 0) {
        printf("MQTT publish failed, ret=%d\n", ret);
    }
}

// 处理串口命令
static void handle_command(unsigned char cmd)
{
    printf("Received command: 0x%02X\n", cmd);

    switch (cmd) {
        case CMD_OPEN_CONTROL_CENTER:
            // 切换到对话界面
            mqtt_publish("{\"cmd\":\"switch\",\"display\":\"home\",\"data\":{}}");
            start_program(g_control_center_path, "control_center", &g_control_center_pid);
         //   start_program(g_sound_app_path, "sound_app", &g_sound_app_pid);
            break;

        case CMD_CLOSE_CONTROL_CENTER:
            // 切换回主界面
         //   mqtt_publish("{\"cmd\":\"switch\",\"display\":\"home\",\"data\":{}}");
            stop_program("control_center", &g_control_center_pid);
                        mqtt_publish("{\"cmd\":\"switch\",\"display\":\"home\",\"data\":{}}");
      //      stop_program("sound_app", &g_sound_app_pid);
            break;

        case CMD_OPEN_SOUND_APP:
            //start_program(SOUND_APP_PATH, "sound_app", &g_sound_app_pid);
            break;

        case CMD_CLOSE_SOUND_APP:
            //stop_program("sound_app", &g_sound_app_pid);
            break;

        default:
            printf("Unknown command: 0x%02X\n", cmd);
            break;
    }
}

// 验证并解析串口数据
static int parse_serial_data(const unsigned char *data, int len, unsigned char *cmd)
{
    printf("Received frame (%d bytes): ", len);
    for (int i = 0; i < len; i++) {
        printf("%02X ", data[i]);
    }
    printf("\n");
    fflush(stdout);

    // 验证至少有9字节
    if (len < 9) {
        printf("Frame too short\n");
        return -1;
    }

    // 验证前8字节固定头
    static const unsigned char header[] = {0x49, 0x00, 0x01, 0x00, 0x05, 0x10, 0x02, 0x01};
    if (memcmp(data, header, 8) != 0) {
        printf("Invalid header\n");
        return -1;
    }

    // 第9字节是命令
    *cmd = data[8];
    return 0;
}

int main(int argc, char *argv[])
{
    unsigned char frame_buffer[256];
    int frame_len = 0;
    int in_frame = 0;

    // 解析命令行参数
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-c") == 0 || strcmp(argv[i], "--control-center") == 0) {
            if (i + 1 < argc) {
                g_control_center_path = argv[++i];
            } else {
                fprintf(stderr, "Error: %s requires a path argument\n", argv[i]);
                return 1;
            }
        } else if (strcmp(argv[i], "-s") == 0 || strcmp(argv[i], "--sound-app") == 0) {
            if (i + 1 < argc) {
                g_sound_app_path = argv[++i];
            } else {
                fprintf(stderr, "Error: %s requires a path argument\n", argv[i]);
                return 1;
            }
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            printf("Usage: %s [options]\n", argv[0]);
            printf("Options:\n");
            printf("  -c, --control-center <path>  Path to control_center (default: %s)\n", DEFAULT_CONTROL_CENTER_PATH);
            printf("  -s, --sound-app <path>       Path to sound_app (default: %s)\n", DEFAULT_SOUND_APP_PATH);
            printf("  -h, --help                   Show this help message\n");
            return 0;
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            fprintf(stderr, "Use -h or --help for usage information\n");
            return 1;
        }
    }

    // 设置默认路径
    if (g_control_center_path == NULL) {
        g_control_center_path = DEFAULT_CONTROL_CENTER_PATH;
    }
    if (g_sound_app_path == NULL) {
        g_sound_app_path = DEFAULT_SOUND_APP_PATH;
    }

    // 设置信号处理
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // 打开串口
    g_serial_fd = open(SERIAL_DEVICE, O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (g_serial_fd < 0) {
        perror("Failed to open serial port");
        return 1;
    }

    // 配置串口
    if (configure_serial(g_serial_fd, SERIAL_BAUDRATE) != 0) {
        close(g_serial_fd);
        return 1;
    }

    printf("Serial monitor started on %s @ %d baud\n", SERIAL_DEVICE, SERIAL_BAUDRATE);
    printf("Control center path: %s\n", g_control_center_path);
    printf("Sound app path: %s\n", g_sound_app_path);
    printf("Waiting for commands... (frame timeout=%dms)\n", FRAME_TIMEOUT_MS);

    // 主循环 - 使用超时机制判断帧结束
    while (g_running) {
        fd_set readfds;
        struct timeval timeout;

        FD_ZERO(&readfds);
        FD_SET(g_serial_fd, &readfds);

        // 设置超时：帧内短超时，帧间长超时
        if (in_frame) {
            // 正在接收帧，使用短超时判断帧结束
            timeout.tv_sec = 0;
            timeout.tv_usec = FRAME_TIMEOUT_MS * 1000;
        } else {
            // 空闲状态，使用长超时
            timeout.tv_sec = 1;
            timeout.tv_usec = 0;
        }

        int ret = select(g_serial_fd + 1, &readfds, NULL, NULL, &timeout);
        if (ret < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("select failed");
            break;
        }

        if (ret == 0) {
            // 超时
            if (in_frame && frame_len > 0) {
                // 帧超时，处理收到的数据
                unsigned char cmd;
                if (parse_serial_data(frame_buffer, frame_len, &cmd) == 0) {
                    handle_command(cmd);
                }
                frame_len = 0;
                in_frame = 0;
            }
            continue;
        }

        // 读取串口数据
        unsigned char byte;
        int bytes_read = read(g_serial_fd, &byte, 1);
        if (bytes_read < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                continue;
            }
            perror("read failed");
            break;
        }

        if (bytes_read == 0) {
            continue;
        }

        // 收到数据，加入帧缓冲
        if (frame_len < (int)sizeof(frame_buffer)) {
            frame_buffer[frame_len++] = byte;
            in_frame = 1;
        }
    }

    // 清理
    printf("Cleaning up...\n");

    if (g_control_center_pid > 0) {
        stop_program("control_center", &g_control_center_pid);
    }
    if (g_sound_app_pid > 0) {
        stop_program("sound_app", &g_sound_app_pid);
    }

    if (g_serial_fd >= 0) {
        close(g_serial_fd);
    }

    printf("Serial monitor stopped\n");
    return 0;
}