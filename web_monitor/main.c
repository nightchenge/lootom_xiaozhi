// SPDX-License-Identifier: GPL-3.0-only
/*
 * Web Monitor - 主程序入口
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include "web_server.h"

static volatile int g_running = 1;

static void signal_handler(int sig) {
    if (sig == SIGINT || sig == SIGTERM) {
        printf("\nReceived signal %d, exiting...\n", sig);
        g_running = 0;
    }
}

static void print_usage(const char *prog) {
    printf("Usage: %s [options]\n", prog);
    printf("Options:\n");
    printf("  -p <port>     HTTP port (default: 8080)\n");
    printf("  -r <path>     Web root directory (default: /var/www/html)\n");
    printf("  -h            Show this help message\n");
    printf("\nExample:\n");
    printf("  %s -p 8080 -r /var/www/html\n", prog);
}

int main(int argc, char *argv[]) {
    int port = 8080;
    char web_root[256] = "/var/www/html";

    // 解析命令行参数
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-p") == 0 && i + 1 < argc) {
            port = atoi(argv[++i]);
            if (port <= 0 || port > 65535) {
                fprintf(stderr, "Invalid port: %s\n", argv[i]);
                return 1;
            }
        } else if (strcmp(argv[i], "-r") == 0 && i + 1 < argc) {
            strncpy(web_root, argv[++i], sizeof(web_root) - 1);
        } else if (strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    // 设置信号处理
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // 设置静态文件根目录
    web_server_set_root(web_root);

    // 启动Web服务器
    printf("Starting web monitor...\n");
    printf("Port: %d\n", port);
    printf("Web root: %s\n", web_root);

    if (web_server_start() != 0) {
        fprintf(stderr, "Failed to start web server\n");
        return 1;
    }

    printf("Web monitor started. Access: http://<device-ip>:%d/\n", port);
    printf("Press Ctrl+C to stop.\n");

    // 主循环
    while (g_running) {
        sleep(1);
    }

    printf("Web monitor stopped.\n");
    return 0;
}