# 顶层 Makefile
# 编译所有子项目

# 子项目列表
SUBDIRS := control_center sound_app serial_monitor web_monitor

# 默认目标：编译所有子项目
all: $(SUBDIRS)

# 编译各子项目
$(SUBDIRS):
	$(MAKE) -C $@

# 清理所有子项目
clean:
	for dir in $(SUBDIRS); do \
		$(MAKE) -C $$dir clean; \
	done

# 完全清理
distclean:
	for dir in $(SUBDIRS); do \
		$(MAKE) -C $$dir distclean; \
	done

# 编译并传输到设备
deploy: all
	scp control_center/control_center sound_app/sound_app serial_monitor/serial_monitor web_monitor/web_monitor r329:/tmp/

.PHONY: all clean distclean deploy $(SUBDIRS)