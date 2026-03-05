# serial_monitor Makefile
include ../common.mk

INCLUDE_PATHS := $(COMMON_INCLUDE_PATHS)
LIBRARY_PATHS := $(COMMON_LIBRARY_PATHS)

objs := serial_monitor.o

app = serial_monitor
all: ${app}
${app}: $(objs)
	$(CXX) $(SYSROOT_FLAG) $(CXX_STANDARD) $(INCLUDE_PATHS) $(LIBRARY_PATHS) -o $@ $^ -static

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