# Makefile for Sender and Receiver Demo

# 编译器和标志
CXX = g++
CXXFLAGS = -std=c++14 -Wall -O2 -fPIC
INCLUDES = -I. -I./pack -I./network -I./event_base -I./libRaptorQ/src -I./av_codec
LDFLAGS = -L./libRaptorQ/build/lib

# 库
LIBS = -lRaptorQ -lpthread

# 自动检测 libevent 路径
LIBEVENT_PREFIX := $(shell brew --prefix libevent 2>/dev/null || echo "/usr/local")
INCLUDES += -I$(LIBEVENT_PREFIX)/include
LDFLAGS += -L$(LIBEVENT_PREFIX)/lib
LIBS += -levent -levent_core

# FFmpeg 配置（用于音视频模块）
FFMPEG_CFLAGS := $(shell pkg-config --cflags libavcodec libavformat libswscale libswresample libavutil 2>/dev/null)
FFMPEG_LIBS := $(shell pkg-config --libs libavcodec libavformat libswscale libswresample libavutil 2>/dev/null)

# 如果 pkg-config 失败，尝试使用 Homebrew 路径
ifeq ($(FFMPEG_LIBS),)
    FFMPEG_PREFIX := $(shell brew --prefix ffmpeg 2>/dev/null || echo "/usr/local")
    FFMPEG_CFLAGS = -I$(FFMPEG_PREFIX)/include
    FFMPEG_LIBS = -L$(FFMPEG_PREFIX)/lib -lavcodec -lavformat -lswscale -lswresample -lavutil
endif

# 构建目录
BUILD_DIR = build

# 源文件
SENDER_SRC = sender_demo.cpp sender.cpp send_center.cpp
RECEIVER_SRC = receiver_demo.cpp receiver.cpp receiver_center.cpp
AV_SENDER_SRC = av_sender_demo.cpp sender.cpp send_center.cpp
AV_RECEIVER_SRC = av_receiver_demo.cpp receiver.cpp receiver_center.cpp
STREAM_SENDER_SRC = stream_sender_demo.cpp sender.cpp send_center.cpp
STREAM_RECEIVER_SRC = stream_receiver_demo.cpp receiver.cpp receiver_center.cpp

NETWORK_OBJS = network/build/network_server.o network/build/network_client.o
EVENT_OBJS = event_base/build/event_loop.o
PACK_LIB = pack/build/librqpack.a
AV_CODEC_LIB = av_codec/build/libavcodec_module.a
STREAM_LIB = av_codec/build/libstream.a

# SDL2 配置
SDL2_CFLAGS := $(shell pkg-config --cflags sdl2 2>/dev/null)
SDL2_LIBS := $(shell pkg-config --libs sdl2 2>/dev/null)

ifeq ($(SDL2_LIBS),)
    SDL2_PREFIX := $(shell brew --prefix sdl2 2>/dev/null || echo "/usr/local")
    SDL2_CFLAGS = -I$(SDL2_PREFIX)/include
    SDL2_LIBS = -L$(SDL2_PREFIX)/lib -lSDL2
endif

# 目标文件
SENDER_OBJS = $(addprefix $(BUILD_DIR)/, $(SENDER_SRC:.cpp=.o))
RECEIVER_OBJS = $(addprefix $(BUILD_DIR)/, $(RECEIVER_SRC:.cpp=.o))
AV_SENDER_OBJS = $(addprefix $(BUILD_DIR)/, $(AV_SENDER_SRC:.cpp=.o))
AV_RECEIVER_OBJS = $(addprefix $(BUILD_DIR)/, $(AV_RECEIVER_SRC:.cpp=.o))
STREAM_SENDER_OBJS = $(addprefix $(BUILD_DIR)/, $(STREAM_SENDER_SRC:.cpp=.o))
STREAM_RECEIVER_OBJS = $(addprefix $(BUILD_DIR)/, $(STREAM_RECEIVER_SRC:.cpp=.o))

# 可执行文件
SENDER_EXE = $(BUILD_DIR)/sender_demo
RECEIVER_EXE = $(BUILD_DIR)/receiver_demo
AV_SENDER_EXE = $(BUILD_DIR)/av_sender_demo
AV_RECEIVER_EXE = $(BUILD_DIR)/av_receiver_demo
STREAM_SENDER_EXE = $(BUILD_DIR)/stream_sender_demo
STREAM_RECEIVER_EXE = $(BUILD_DIR)/stream_receiver_demo

# 默认目标
.PHONY: all
all: check-deps $(BUILD_DIR) $(SENDER_EXE) $(RECEIVER_EXE)
	@echo ""
	@echo "=========================================="
	@echo "编译完成！"
	@echo "发送端: $(SENDER_EXE)"
	@echo "接收端: $(RECEIVER_EXE)"
	@echo "=========================================="
	@echo ""
	@echo "提示: 使用 'make av' 编译音视频版本"

# 音视频版本目标
.PHONY: av
av: check-deps check-ffmpeg $(BUILD_DIR) build-av-codec $(AV_SENDER_EXE) $(AV_RECEIVER_EXE)
	@echo ""
	@echo "=========================================="
	@echo "音视频版本编译完成（带 RaptorQ FEC）！"
	@echo "  发送端: $(AV_SENDER_EXE)"
	@echo "  接收端: $(AV_RECEIVER_EXE)"
	@echo "=========================================="

# 视频流版本目标（实时采集 + 显示）
.PHONY: stream
stream: check-deps check-ffmpeg check-sdl2 $(BUILD_DIR) build-stream-lib $(STREAM_SENDER_EXE) $(STREAM_RECEIVER_EXE)
	@echo ""
	@echo "=========================================="
	@echo "视频流版本编译完成（带 RaptorQ FEC）！"
	@echo "  发送端: $(STREAM_SENDER_EXE)"
	@echo "  接收端: $(STREAM_RECEIVER_EXE)"
	@echo "=========================================="
	@echo ""
	@echo "用法:"
	@echo "  接收端: $(STREAM_RECEIVER_EXE) <端口>"
	@echo "  发送端: $(STREAM_SENDER_EXE) <地址> <端口> [-c|-s|-u <url>]"
	@echo "    -c  摄像头（默认）"
	@echo "    -s  屏幕采集"
	@echo "    -u  URL 输入"
	@echo "=========================================="

# 构建所有版本
.PHONY: all-versions
all-versions: all av
	@echo ""
	@echo "=========================================="
	@echo "所有版本编译完成！"
	@echo "=========================================="

# 创建构建目录
$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

# 编译 sender_demo
$(SENDER_EXE): $(SENDER_OBJS) $(NETWORK_OBJS) $(EVENT_OBJS) $(PACK_LIB)
	@echo "链接发送端..."
	$(CXX) $(CXXFLAGS) -o $@ $(SENDER_OBJS) $(NETWORK_OBJS) $(EVENT_OBJS) $(PACK_LIB) $(LDFLAGS) $(LIBS)
	@echo "✓ 发送端编译完成: $@"

# 编译 receiver_demo
$(RECEIVER_EXE): $(RECEIVER_OBJS) $(NETWORK_OBJS) $(EVENT_OBJS) $(PACK_LIB)
	@echo "链接接收端..."
	$(CXX) $(CXXFLAGS) -o $@ $(RECEIVER_OBJS) $(NETWORK_OBJS) $(EVENT_OBJS) $(PACK_LIB) $(LDFLAGS) $(LIBS)
	@echo "✓ 接收端编译完成: $@"

# 编译 av_sender_demo
$(AV_SENDER_EXE): $(AV_SENDER_OBJS) $(NETWORK_OBJS) $(EVENT_OBJS) $(PACK_LIB) $(AV_CODEC_LIB)
	@echo "链接音视频发送端..."
	$(CXX) $(CXXFLAGS) -o $@ $(AV_SENDER_OBJS) $(NETWORK_OBJS) $(EVENT_OBJS) $(PACK_LIB) $(AV_CODEC_LIB) $(LDFLAGS) $(LIBS) $(FFMPEG_LIBS)
	@echo "✓ 音视频发送端编译完成: $@"

# 编译 av_receiver_demo
$(AV_RECEIVER_EXE): $(AV_RECEIVER_OBJS) $(NETWORK_OBJS) $(EVENT_OBJS) $(PACK_LIB) $(AV_CODEC_LIB)
	@echo "链接音视频接收端..."
	$(CXX) $(CXXFLAGS) -o $@ $(AV_RECEIVER_OBJS) $(NETWORK_OBJS) $(EVENT_OBJS) $(PACK_LIB) $(AV_CODEC_LIB) $(LDFLAGS) $(LIBS) $(FFMPEG_LIBS)
	@echo "✓ 音视频接收端编译完成: $@"

# 编译 stream_sender_demo
$(STREAM_SENDER_EXE): $(STREAM_SENDER_OBJS) $(NETWORK_OBJS) $(EVENT_OBJS) $(PACK_LIB) $(STREAM_LIB)
	@echo "链接视频流发送端..."
	$(CXX) $(CXXFLAGS) -o $@ $(STREAM_SENDER_OBJS) $(NETWORK_OBJS) $(EVENT_OBJS) $(PACK_LIB) $(STREAM_LIB) $(LDFLAGS) $(LIBS) $(FFMPEG_LIBS) -lavdevice
	@echo "✓ 视频流发送端编译完成: $@"

# 编译 stream_receiver_demo
$(STREAM_RECEIVER_EXE): $(STREAM_RECEIVER_OBJS) $(NETWORK_OBJS) $(EVENT_OBJS) $(PACK_LIB) $(STREAM_LIB)
	@echo "链接视频流接收端..."
	$(CXX) $(CXXFLAGS) -o $@ $(STREAM_RECEIVER_OBJS) $(NETWORK_OBJS) $(EVENT_OBJS) $(PACK_LIB) $(STREAM_LIB) $(LDFLAGS) $(LIBS) $(FFMPEG_LIBS) -lavdevice $(SDL2_LIBS)
	@echo "✓ 视频流接收端编译完成: $@"

# 编译 sender 相关对象文件
$(BUILD_DIR)/sender.o: sender.cpp sender.h common.h
	@echo "编译 sender.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/send_center.o: send_center.cpp send_center.h sender.h
	@echo "编译 send_center.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/sender_demo.o: sender_demo.cpp send_center.h
	@echo "编译 sender_demo.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# 编译 receiver 相关对象文件
$(BUILD_DIR)/receiver.o: receiver.cpp receiver.h common.h
	@echo "编译 receiver.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/receiver_center.o: receiver_center.cpp receiver_center.h receiver.h
	@echo "编译 receiver_center.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/receiver_demo.o: receiver_demo.cpp receiver_center.h
	@echo "编译 receiver_demo.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# 编译音视频版本对象文件
$(BUILD_DIR)/av_sender_demo.o: av_sender_demo.cpp send_center.h av_codec/av_codec.h
	@echo "编译 av_sender_demo.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(FFMPEG_CFLAGS) -c $< -o $@

$(BUILD_DIR)/av_receiver_demo.o: av_receiver_demo.cpp receiver_center.h av_codec/av_codec.h
	@echo "编译 av_receiver_demo.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(FFMPEG_CFLAGS) -c $< -o $@

# 编译视频流版本对象文件
$(BUILD_DIR)/stream_sender_demo.o: stream_sender_demo.cpp send_center.h av_codec/stream_source.h
	@echo "编译 stream_sender_demo.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(FFMPEG_CFLAGS) -c $< -o $@

$(BUILD_DIR)/stream_receiver_demo.o: stream_receiver_demo.cpp receiver_center.h av_codec/stream_display.h
	@echo "编译 stream_receiver_demo.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(FFMPEG_CFLAGS) $(SDL2_CFLAGS) -c $< -o $@

# 构建 av_codec 模块
.PHONY: build-av-codec
build-av-codec:
	@echo "构建 av_codec 模块..."
	@$(MAKE) -C av_codec all

# 构建流处理库
.PHONY: build-stream-lib
build-stream-lib: build-av-codec
	@echo "构建流处理库..."
	@$(MAKE) -C av_codec stream-lib

# 检查依赖并构建子模块
.PHONY: check-deps
check-deps:
	@echo "检查依赖..."
	@command -v $(CXX) >/dev/null 2>&1 || { echo "错误: 未找到 g++"; exit 1; }
	@test -d $(LIBEVENT_PREFIX)/include || { echo "错误: 未找到 libevent (尝试: brew install libevent)"; exit 1; }
	@echo "✓ 依赖检查通过"
	@echo ""
	@echo "构建子模块..."
	@$(MAKE) -C event_base all
	@$(MAKE) -C network all
	@$(MAKE) -C pack all

# 检查 FFmpeg 依赖
.PHONY: check-ffmpeg
check-ffmpeg:
	@echo "检查 FFmpeg 依赖..."
	@pkg-config --exists libavcodec 2>/dev/null || \
		(test -d "$$(brew --prefix ffmpeg 2>/dev/null)/include" 2>/dev/null) || \
		{ echo "错误: 未找到 FFmpeg (尝试: brew install ffmpeg)"; exit 1; }
	@echo "✓ FFmpeg 检查通过"

# 检查 SDL2 依赖
.PHONY: check-sdl2
check-sdl2:
	@echo "检查 SDL2 依赖..."
	@pkg-config --exists sdl2 2>/dev/null || \
		(test -d "$$(brew --prefix sdl2 2>/dev/null)/include" 2>/dev/null) || \
		{ echo "错误: 未找到 SDL2 (尝试: brew install sdl2)"; exit 1; }
	@echo "✓ SDL2 检查通过"

# 强制重新构建子模块
.PHONY: rebuild-deps
rebuild-deps:
	@echo "重新构建所有子模块..."
	@$(MAKE) -C event_base clean && $(MAKE) -C event_base all
	@$(MAKE) -C network clean && $(MAKE) -C network all
	@$(MAKE) -C pack clean && $(MAKE) -C pack all
	@$(MAKE) -C av_codec clean && $(MAKE) -C av_codec all
	@echo "✓ 子模块重新构建完成"

# 清理
.PHONY: clean
clean:
	@echo "清理构建文件..."
	rm -rf $(BUILD_DIR)
	@echo "✓ 清理完成"

# 深度清理（包括子模块）
.PHONY: distclean
distclean: clean
	@echo "清理所有子模块..."
	@$(MAKE) -C pack clean
	@$(MAKE) -C network clean
	@$(MAKE) -C event_base clean
	@$(MAKE) -C av_codec clean 2>/dev/null || true
	@echo "✓ 深度清理完成"

# 运行发送端
.PHONY: run-sender
run-sender: $(SENDER_EXE)
	@echo "运行发送端..."
	$(SENDER_EXE) 127.0.0.1 9000

# 运行接收端
.PHONY: run-receiver
run-receiver: $(RECEIVER_EXE)
	@echo "运行接收端..."
	$(RECEIVER_EXE) 9000

# 运行音视频发送端
.PHONY: run-av-sender
run-av-sender: $(AV_SENDER_EXE)
	@echo "用法: $(AV_SENDER_EXE) <媒体文件> <服务器地址> <端口>"
	@echo "示例: $(AV_SENDER_EXE) video.mp4 127.0.0.1 9000"

# 运行音视频接收端
.PHONY: run-av-receiver
run-av-receiver: $(AV_RECEIVER_EXE)
	@echo "用法: $(AV_RECEIVER_EXE) <端口> <输出文件>"
	@echo "示例: $(AV_RECEIVER_EXE) 9000 output.mp4"

# 测试（在两个终端中运行）
.PHONY: test
test: all
	@echo ""
	@echo "=========================================="
	@echo "测试说明："
	@echo "1. 在终端1中运行: make run-receiver"
	@echo "2. 在终端2中运行: make run-sender"
	@echo "=========================================="

# 音视频测试说明
.PHONY: test-av
test-av: av
	@echo ""
	@echo "=========================================="
	@echo "音视频测试说明："
	@echo "1. 在终端1中运行: $(AV_RECEIVER_EXE) 9000 output.mp4"
	@echo "2. 在终端2中运行: $(AV_SENDER_EXE) input.mp4 127.0.0.1 9000"
	@echo "=========================================="

# 帮助
.PHONY: help
help:
	@echo "可用目标："
	@echo ""
	@echo "  基础版本:"
	@echo "    make all            - 编译基础版本（默认）"
	@echo "    make sender         - 仅编译发送端"
	@echo "    make receiver       - 仅编译接收端"
	@echo ""
	@echo "  音视频文件传输 (需要 FFmpeg):"
	@echo "    make av             - 编译音视频版本"
	@echo "    make av-sender      - 仅编译音视频发送端"
	@echo "    make av-receiver    - 仅编译音视频接收端"
	@echo ""
	@echo "  视频流实时传输 (需要 FFmpeg + SDL2):"
	@echo "    make stream         - 编译视频流版本"
	@echo "    make stream-sender  - 仅编译视频流发送端"
	@echo "    make stream-receiver - 仅编译视频流接收端"
	@echo ""
	@echo "  其他:"
	@echo "    make all-versions   - 编译所有版本"
	@echo "    make rebuild-deps   - 重新构建所有依赖"
	@echo "    make clean          - 清理构建文件"
	@echo "    make distclean      - 深度清理（包括子模块）"
	@echo "    make help           - 显示此帮助"

# 单独编译目标
.PHONY: sender receiver av-sender av-receiver stream-sender stream-receiver
sender: check-deps $(BUILD_DIR) $(SENDER_EXE)
receiver: check-deps $(BUILD_DIR) $(RECEIVER_EXE)
av-sender: check-deps check-ffmpeg $(BUILD_DIR) build-av-codec $(AV_SENDER_EXE)
av-receiver: check-deps check-ffmpeg $(BUILD_DIR) build-av-codec $(AV_RECEIVER_EXE)
stream-sender: check-deps check-ffmpeg check-sdl2 $(BUILD_DIR) build-stream-lib $(STREAM_SENDER_EXE)
stream-receiver: check-deps check-ffmpeg check-sdl2 $(BUILD_DIR) build-stream-lib $(STREAM_RECEIVER_EXE)