# control_center Makefile
include ../common.mk

INCLUDE_PATHS := $(COMMON_INCLUDE_PATHS) \
                 -I$(LIB_BASE_DIR)/curl-7.88.1/tmp/include \
                 -I$(LIB_BASE_DIR)/boost_1_69_0/tmp/include \
                 -I$(LIB_BASE_DIR)/openssl-1.1.1c/out/include \
                 -I$(LIB_BASE_DIR)/websocketpp-0.8.1/build/wsbsocketpp-arm/include \
                 -I$(LIB_BASE_DIR)/mosquitto-2.0.18/include

LIBRARY_PATHS := $(COMMON_LIBRARY_PATHS) \
                 -L$(LIB_BASE_DIR)/boost_1_69_0/tmp/lib \
                 -L$(LIB_BASE_DIR)/openssl-1.1.1c/out/lib \
                 -L$(LIB_BASE_DIR)/curl-7.88.1/tmp/lib \
                 -L$(LIB_BASE_DIR)/websocketpp-0.8.1/build/wsbsocketpp-arm/lib \
                 -L$(LIB_BASE_DIR)/mosquitto-2.0.18/lib

objs := control_center.o websocket_client.o ipc_udp.o http.o uuid.o mqtt_gui.o cJSON.o

app = control_center
all: ${app}
${app}: $(objs)
	$(CXX) $(SYSROOT_FLAG) $(CXX_STANDARD) $(INCLUDE_PATHS) $(LIBRARY_PATHS) -o $@ $^ -lboost_system -lcurl -lssl -lcrypto -lpthread -lmosquitto -static

%.o : %.c
	$(CC) $(SYSROOT_FLAG) $(INCLUDE_PATHS) $(LIBRARY_PATHS) -g -Wp,-MD,.$@.d -g -c -o $@  $<

%.o : %.cpp
	$(CXX) $(SYSROOT_FLAG) $(CXX_STANDARD) $(INCLUDE_PATHS) $(LIBRARY_PATHS) -g -Wp,-MD,.$@.d -g -c -o $@  $<

# 需要判断是否存在依赖文件
dep_files := $(foreach f, $(objs), .$(f).d)
dep_files := $(wildcard $(dep_files))

# 把依赖文件包含进来
ifneq ($(dep_files),)
  include $(dep_files)
endif

clean:
	rm -f *.o .*.d ${app}

distclean:
	rm -f $(dep_files) *.o ${app}

opus_test: opus.cpp
	$(CXX) $(INCLUDE_PATHS) $(LIBRARY_PATHS) -DTEST -I ./ -o $@ $^ -lopus -lspeexdsp