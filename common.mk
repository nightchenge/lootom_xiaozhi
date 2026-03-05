# 公共配置文件
# Set the STAGING_DIR environment variable
SDK_ROOT := /home/nightchen/workspace/projects/r329/ltciit-sdk-r329
STAGING_DIR := $(SDK_ROOT)/prebuilt/gcc/linux-x86/aarch64/toolchain-sunxi-musl-gcc-830/toolchain/bin
export STAGING_DIR
SYSROOT := $(SDK_ROOT)/prebuilt/gcc/linux-x86/aarch64/toolchain-sunxi-musl-gcc-830/toolchain/aarch64-openwrt-linux

# 设置交叉编译工具链前缀
CROSS_COMPILE := aarch64-openwrt-linux-

# 编译器
CC := $(STAGING_DIR)/$(CROSS_COMPILE)gcc
CXX := $(STAGING_DIR)/$(CROSS_COMPILE)g++

# 添加头文件包含路径
GCC_INCLUDE_DIR := $(SDK_ROOT)/prebuilt/gcc/linux-x86/aarch64/toolchain-sunxi-musl-gcc-830/toolchain/lib/gcc/aarch64-openwrt-linux-musl/8.3.0/include
TOOLCHAIN_INCLUDE := $(SDK_ROOT)/prebuilt/gcc/linux-x86/aarch64/toolchain-sunxi-musl-gcc-830/toolchain/include
CXX_INCLUDE_DIR := $(SDK_ROOT)/prebuilt/gcc/linux-x86/aarch64/toolchain-sunxi-musl-gcc-830/toolchain/aarch64-openwrt-linux-musl/include/c++/8.3.0
CXX_INCLUDE_DIR_ARCH := $(CXX_INCLUDE_DIR)/aarch64-openwrt-linux-musl
MUSL_INCLUDE := $(SDK_ROOT)/prebuilt/gcc/linux-x86/aarch64/toolchain-sunxi-musl-gcc-830/toolchain/aarch64-openwrt-linux-musl/include
MUSL_SYS_INCLUDE := $(SDK_ROOT)/prebuilt/gcc/linux-x86/aarch64/toolchain-sunxi-musl-gcc-830/toolchain/aarch64-openwrt-linux-musl/sys-include

# 公共头文件路径（注意顺序：musl sys-include需要在C++头文件之后，因为cstdlib使用#include_next查找stdlib.h）
COMMON_INCLUDE_PATHS := -I. -nostdinc -isystem $(CXX_INCLUDE_DIR) -isystem $(CXX_INCLUDE_DIR_ARCH) -isystem $(MUSL_SYS_INCLUDE) -isystem $(GCC_INCLUDE_DIR) -isystem $(TOOLCHAIN_INCLUDE) -isystem $(SYSROOT)/include

# 公共库文件路径
COMMON_LIBRARY_PATHS := -L$(SYSROOT)/lib

# 定义 C++ 标准
CXX_STANDARD := -std=c++17

# SYSROOT 标志
SYSROOT_FLAG := --sysroot=$(SYSROOT)

# 第三方库路径（相对于子项目目录，需要 ../ 跳到 xiaozhi-linux，再 ../ 跳到 xiaozhi）
LIB_BASE_DIR := ../..

# 第三方库头文件路径
LIB_INCLUDE_PATHS := -I$(LIB_BASE_DIR)/curl-7.88.1/tmp/include \
                      -I$(LIB_BASE_DIR)/boost_1_69_0/tmp/include \
                      -I$(LIB_BASE_DIR)/openssl-1.1.1c/out/include \
                      -I$(LIB_BASE_DIR)/websocketpp-0.8.1/build/wsbsocketpp-arm/include \
                      -I$(LIB_BASE_DIR)/mosquitto-2.0.18/include \
                      -I$(LIB_BASE_DIR)/alsa-lib-1.2.10/out/include \
                      -I$(LIB_BASE_DIR)/opus-1.5.2/out/include \
                      -I$(LIB_BASE_DIR)/speexdsp-1.2rc3/out/include

# 第三方库文件路径
LIB_LIBRARY_PATHS := -L$(LIB_BASE_DIR)/boost_1_69_0/tmp/lib \
                     -L$(LIB_BASE_DIR)/openssl-1.1.1c/out/lib \
                     -L$(LIB_BASE_DIR)/curl-7.88.1/tmp/lib \
                     -L$(LIB_BASE_DIR)/websocketpp-0.8.1/build/wsbsocketpp-arm/lib \
                     -L$(LIB_BASE_DIR)/mosquitto-2.0.18/lib \
                     -L$(LIB_BASE_DIR)/alsa-lib-1.2.10/out/lib \
                     -L$(LIB_BASE_DIR)/opus-1.5.2/out/lib \
                     -L$(LIB_BASE_DIR)/speexdsp-1.2rc3/out/lib