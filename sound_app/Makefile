# sudo apt-get install libopus-dev libavresample-dev libswresample-dev libspeexdsp-dev

CROSS_COMPILE := aarch64-openwrt-linux-

INCLUDE_PATHS :=  -I/home/v3s/code/r329/alsa-lib-1.2.10/out/include -I/home/v3s/code/r329/opus-1.5.2/out/include -I/home/v3s/code/r329/speexdsp-1.2rc3/out/include 

# 添加库文件链接路径
LIBRARY_PATHS := -L/home/v3s/code/r329/alsa-lib-1.2.10/out/lib -L/home/v3s/code/r329/opus-1.5.2/out/lib -L/home/v3s/code/r329/speexdsp-1.2rc3/out/lib 

objs := sound_app.o aplay.o record.o opus.o ipc_udp.o

app = sound_app
all: ${app}
${app}: $(objs)
	${CROSS_COMPILE}g++ ${INCLUDE_PATHS} ${LIBRARY_PATHS}  -o $@ $^ -lasound -pthread -lopus -lspeexdsp -static


# 需要判断是否存在依赖文件
# .main.o.d .sub.o.d
dep_files := $(foreach f, $(objs), .$(f).d)
dep_files := $(wildcard $(dep_files))

# 把依赖文件包含进来
ifneq ($(dep_files),)
  include $(dep_files)
endif


%.o : %.c
	${CROSS_COMPILE}gcc  ${INCLUDE_PATHS} ${LIBRARY_PATHS} -I ./ -Wp,-MD,.$@.d -g -c -o $@  $<

%.o : %.cpp
	${CROSS_COMPILE}g++ ${INCLUDE_PATHS} ${LIBRARY_PATHS} -I ./ -Wp,-MD,.$@.d -g -c -o $@  $<

test:
	${CROSS_COMPILE}gcc  ${INCLUDE_PATHS} ${LIBRARY_PATHS} testrecord.c -o testrecord  -lasound -pthread -lopus -lspeexdsp  -static
clean:
	rm *.o ${app} -f

distclean:
	rm  $(dep_files) *.o ${app} -f

opus_test: opus.cpp
	g++ -DTEST -I ./ -o $@ $^ -lopus  -lspeexdsp
