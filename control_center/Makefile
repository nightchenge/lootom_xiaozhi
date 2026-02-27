# Set the STAGING_DIR environment variable
#STAGING_DIR := /home/v3s/code/ltciit-sdk-r329/out/r329-ltciit_hht_pro/staging_dir
# 设置交叉编译工具链前缀
CROSS_COMPILE := aarch64-openwrt-linux-

# 添加头文件包含路径
INCLUDE_PATHS :=  -I/home/v3s/code/r329/curl-7.88.1/tmp/include -I/home/v3s/code/r329/boost_1_69_0/tmp/include -I/home/v3s/code/r329/openssl-1.1.1c/out/include -I/home/v3s/code/r329/websocketpp-0.8.1/build/wsbsocketpp-arm/include 

# 添加库文件链接路径
LIBRARY_PATHS := -L/home/v3s/code/r329/boost_1_69_0/tmp/lib -L/home/v3s/code/r329/openssl-1.1.1c/out/lib -L/home/v3s/code/r329/curl-7.88.1/tmp/lib  -L/home/v3s/code/r329/websocketpp-0.8.1/build/wsbsocketpp-arm/lib 

# sudo apt-get install libopus-dev libavresample-dev libswresample-dev libspeexdsp-dev

# 定义 C++ 标准
CXX_STANDARD := -std=c++17

objs := control_center.o websocket_client.o ipc_udp.o http.o uuid.o

app = control_center
all: ${app}
${app}: $(objs)
	# 直接使用设置好的 STAGING_DIR 环境变量
	${CROSS_COMPILE}g++ ${CXX_STANDARD} ${INCLUDE_PATHS} ${LIBRARY_PATHS} -o $@ $^ -lboost_system -lcurl -lssl -lcrypto -lpthread  -static

%.o : %.c
	# 直接使用设置好的 STAGING_DIR 环境变量
	${CROSS_COMPILE}gcc ${CXX_STANDARD} ${INCLUDE_PATHS} ${LIBRARY_PATHS} -g -Wp,-MD,.$@.d -g -c -o $@  $<

%.o : %.cpp
	# 直接使用设置好的 STAGING_DIR 环境变量
	${CROSS_COMPILE}g++ ${CXX_STANDARD} ${INCLUDE_PATHS} ${LIBRARY_PATHS} -g -Wp,-MD,.$@.d -g -c -o $@  $<


# 需要判断是否存在依赖文件
# .main.o.d .sub.o.d
dep_files := $(foreach f, $(objs), .$(f).d)
dep_files := $(wildcard $(dep_files))

# 把依赖文件包含进来
ifneq ($(dep_files),)
  include $(dep_files)
endif


%.o : %.c
	${CROSS_COMPILE}gcc ${CXX_STANDARD} ${INCLUDE_PATHS} -g -Wp,-MD,.$@.d -g -c -o $@  $<

%.o : %.cpp
	${CROSS_COMPILE}g++ ${CXX_STANDARD} ${INCLUDE_PATHS} -g -Wp,-MD,.$@.d -g -c -o $@  $<

clean:
	rm *.o ${app} -f

distclean:
	rm  $(dep_files) *.o ${app} -f

opus_test: opus.cpp
	${CROSS_COMPILE}g++ ${INCLUDE_PATHS} ${LIBRARY_PATHS} -DTEST -I ./ -o $@ $^ -lopus  -lspeexdsp