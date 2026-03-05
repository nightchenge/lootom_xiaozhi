# sound_app Makefile
include ../common.mk

INCLUDE_PATHS := $(COMMON_INCLUDE_PATHS) \
                 -I$(LIB_BASE_DIR)/alsa-lib-1.2.10/out/include \
                 -I$(LIB_BASE_DIR)/opus-1.5.2/out/include \
                 -I$(LIB_BASE_DIR)/speexdsp-1.2rc3/out/include

LIBRARY_PATHS := $(COMMON_LIBRARY_PATHS) \
                 -L$(LIB_BASE_DIR)/alsa-lib-1.2.10/out/lib \
                 -L$(LIB_BASE_DIR)/opus-1.5.2/out/lib \
                 -L$(LIB_BASE_DIR)/speexdsp-1.2rc3/out/lib

objs := sound_app.o aplay.o record.o opus.o ipc_udp.o

app = sound_app
all: ${app}
${app}: $(objs)
	$(CXX) $(SYSROOT_FLAG) $(CXX_STANDARD) $(INCLUDE_PATHS) $(LIBRARY_PATHS) -o $@ $^ -lasound -lpthread -lopus -lspeexdsp -static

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

test:
	$(CC) $(SYSROOT_FLAG) $(INCLUDE_PATHS) $(LIBRARY_PATHS) testrecord.c -o testrecord -lasound -lpthread -lopus -lspeexdsp -static

opus_test: opus.cpp
	g++ -DTEST -I ./ -o $@ $^ -lopus -lspeexdsp