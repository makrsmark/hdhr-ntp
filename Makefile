CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra
BUILD_DIR := build
LIB_DIR := vendor/libhdhomerun
UNAME_S := $(shell uname -s)

LIB_SOURCES := hdhomerun_channels.c hdhomerun_channelscan.c hdhomerun_control.c \
	hdhomerun_debug.c hdhomerun_device.c hdhomerun_device_selector.c \
	hdhomerun_discover.c hdhomerun_os_posix.c hdhomerun_pkt.c hdhomerun_sock.c \
	hdhomerun_sock_posix.c hdhomerun_video.c

ifeq ($(UNAME_S),Darwin)
LIB_SOURCES += hdhomerun_sock_getifaddrs.c
LIBRARY := $(BUILD_DIR)/libhdhomerun.dylib
SHARED_FLAGS := -dynamiclib -Wl,-install_name,@rpath/libhdhomerun.dylib
RPATH := -Wl,-rpath,@loader_path
else ifeq ($(UNAME_S),Linux)
LIB_SOURCES += hdhomerun_sock_netlink.c
LIBRARY := $(BUILD_DIR)/libhdhomerun.so
SHARED_FLAGS := -shared -Wl,-soname,libhdhomerun.so
RPATH := -Wl,-rpath,'$$ORIGIN'
else
$(error Unsupported operating system: $(UNAME_S))
endif

LIB_SOURCES := $(addprefix $(LIB_DIR)/,$(LIB_SOURCES))
LIB_HEADERS := $(wildcard $(LIB_DIR)/*.h)

.PHONY: all test clean
all: $(BUILD_DIR)/hdhr-ntp

$(BUILD_DIR):
	mkdir -p $@

$(LIBRARY): $(LIB_SOURCES) $(LIB_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -Wno-unused-parameter -std=gnu11 -fPIC $(SHARED_FLAGS) $(LIB_SOURCES) -pthread -o $@

$(BUILD_DIR)/hdhr-ntp: hdhr-ntp.c $(LIBRARY) $(LIB_HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c11 hdhr-ntp.c -L$(BUILD_DIR) -lhdhomerun $(RPATH) $(LDFLAGS) -o $@

$(BUILD_DIR)/test-l1-time: test-l1-time.c hdhr-ntp.c $(LIB_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c11 test-l1-time.c $(LDFLAGS) -o $@

test: $(BUILD_DIR)/test-l1-time
	./$(BUILD_DIR)/test-l1-time

clean:
	rm -f $(BUILD_DIR)/hdhr-ntp $(BUILD_DIR)/test-l1-time $(BUILD_DIR)/libhdhomerun.so $(BUILD_DIR)/libhdhomerun.dylib
