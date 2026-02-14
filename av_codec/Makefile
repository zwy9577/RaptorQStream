# Makefile for av_codec module
# 音视频编解码 + 网络传输

CXX = g++
CXXFLAGS = -std=c++14 -Wall -O2 -fPIC
BUILD_DIR = build

# FFmpeg 配置
FFMPEG_CFLAGS := $(shell pkg-config --cflags libavcodec libavformat libswscale libswresample libavutil libavdevice 2>/dev/null)
FFMPEG_LIBS := $(shell pkg-config --libs libavcodec libavformat libswscale libswresample libavutil libavdevice 2>/dev/null)

ifeq ($(FFMPEG_LIBS),)
    FFMPEG_PREFIX := $(shell brew --prefix ffmpeg 2>/dev/null || echo "/usr/local")
    FFMPEG_CFLAGS = -I$(FFMPEG_PREFIX)/include
    FFMPEG_LIBS = -L$(FFMPEG_PREFIX)/lib -lavcodec -lavformat -lswscale -lswresample -lavutil -lavdevice
endif

# SDL2 配置
SDL2_CFLAGS := $(shell pkg-config --cflags sdl2 2>/dev/null)
SDL2_LIBS := $(shell pkg-config --libs sdl2 2>/dev/null)

ifeq ($(SDL2_LIBS),)
    SDL2_PREFIX := $(shell brew --prefix sdl2 2>/dev/null || echo "/usr/local")
    SDL2_CFLAGS = -I$(SDL2_PREFIX)/include
    SDL2_LIBS = -L$(SDL2_PREFIX)/lib -lSDL2
endif

# libevent 配置
LIBEVENT_PREFIX := $(shell brew --prefix libevent 2>/dev/null || echo "/usr/local")

# 包含路径
INCLUDES = -I. -I.. -I../network $(FFMPEG_CFLAGS) -I$(LIBEVENT_PREFIX)/include

# 链接标志
LDFLAGS = -L$(LIBEVENT_PREFIX)/lib

# 库
LIBS = -lpthread -levent -levent_core $(FFMPEG_LIBS)

# network 模块对象
NETWORK_OBJS = ../network/build/network_server.o ../network/build/network_client.o

# 源文件（核心库）
LIB_SRCS = av_codec.cpp av_sender.cpp av_receiver.cpp
LIB_OBJS = $(addprefix $(BUILD_DIR)/, $(LIB_SRCS:.cpp=.o))
LIB = $(BUILD_DIR)/libavcodec_module.a

# 流处理源文件（需要 SDL2）
STREAM_SRCS = stream_source.cpp stream_display.cpp
STREAM_OBJS = $(addprefix $(BUILD_DIR)/, $(STREAM_SRCS:.cpp=.o))
STREAM_LIB = $(BUILD_DIR)/libstream.a

# Demo（音视频文件传输）
SENDER_DEMO = $(BUILD_DIR)/av_sender_demo
RECEIVER_DEMO = $(BUILD_DIR)/av_receiver_demo

# Demo（实时视频流）
STREAM_SENDER_DEMO = $(BUILD_DIR)/stream_sender_demo
STREAM_RECEIVER_DEMO = $(BUILD_DIR)/stream_receiver_demo

.PHONY: all clean check-deps demo lib stream-lib stream-demo

# 默认编译库
all: check-deps build-network $(BUILD_DIR) lib
	@echo "✓ av_codec 模块编译完成"

# 只编译库
lib: $(LIB)

# 编译流处理库（需要 SDL2）
stream-lib: check-sdl2 $(BUILD_DIR) $(STREAM_LIB)
	@echo "✓ stream 库编译完成"

$(STREAM_LIB): $(STREAM_OBJS)
	@echo "创建流处理静态库..."
	ar rcs $@ $^

# 编译文件传输 demo
demo: check-deps build-network $(BUILD_DIR) $(LIB) $(SENDER_DEMO) $(RECEIVER_DEMO)
	@echo ""
	@echo "=========================================="
	@echo "音视频文件传输 Demo 编译完成（无FEC）"
	@echo "  发送端: $(SENDER_DEMO)"
	@echo "  接收端: $(RECEIVER_DEMO)"
	@echo "=========================================="

# 编译实时流 demo
stream-demo: check-deps check-sdl2 build-network $(BUILD_DIR) $(STREAM_LIB) $(STREAM_SENDER_DEMO) $(STREAM_RECEIVER_DEMO)
	@echo ""
	@echo "=========================================="
	@echo "实时视频流 Demo 编译完成（无FEC）"
	@echo "  发送端: $(STREAM_SENDER_DEMO)"
	@echo "  接收端: $(STREAM_RECEIVER_DEMO)"
	@echo ""
	@echo "用法:"
	@echo "  接收端: $(STREAM_RECEIVER_DEMO) <端口>"
	@echo "  发送端: $(STREAM_SENDER_DEMO) <地址> <端口> [-c|-s|-u <url>]"
	@echo "=========================================="

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

# 编译静态库
$(LIB): $(LIB_OBJS)
	@echo "创建静态库..."
	ar rcs $@ $^

# 编译对象文件
$(BUILD_DIR)/av_codec.o: av_codec.cpp av_codec.h
	@echo "编译 av_codec.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/av_sender.o: av_sender.cpp av_sender.h av_codec.h
	@echo "编译 av_sender.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/av_receiver.o: av_receiver.cpp av_receiver.h av_codec.h
	@echo "编译 av_receiver.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# 流处理对象文件
$(BUILD_DIR)/stream_source.o: stream_source.cpp stream_source.h
	@echo "编译 stream_source.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/stream_display.o: stream_display.cpp stream_display.h stream_source.h
	@echo "编译 stream_display.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SDL2_CFLAGS) -c $< -o $@

$(BUILD_DIR)/av_sender_demo.o: av_sender_demo.cpp av_sender.h
	@echo "编译 av_sender_demo.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/av_receiver_demo.o: av_receiver_demo.cpp av_receiver.h
	@echo "编译 av_receiver_demo.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# 流式 demo 对象文件
$(BUILD_DIR)/stream_sender_demo.o: stream_sender_demo.cpp stream_source.h
	@echo "编译 stream_sender_demo.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/stream_receiver_demo.o: stream_receiver_demo.cpp stream_display.h
	@echo "编译 stream_receiver_demo.cpp..."
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SDL2_CFLAGS) -c $< -o $@

# 链接 demo
$(SENDER_DEMO): $(BUILD_DIR)/av_sender_demo.o $(LIB) $(NETWORK_OBJS)
	@echo "链接发送端..."
	$(CXX) $(CXXFLAGS) -o $@ $< $(LIB) $(NETWORK_OBJS) $(LDFLAGS) $(LIBS)
	@echo "✓ 发送端编译完成: $@"

$(RECEIVER_DEMO): $(BUILD_DIR)/av_receiver_demo.o $(LIB) $(NETWORK_OBJS)
	@echo "链接接收端..."
	$(CXX) $(CXXFLAGS) -o $@ $< $(LIB) $(NETWORK_OBJS) $(LDFLAGS) $(LIBS)
	@echo "✓ 接收端编译完成: $@"

# 链接流式 demo
$(STREAM_SENDER_DEMO): $(BUILD_DIR)/stream_sender_demo.o $(STREAM_LIB) $(NETWORK_OBJS)
	@echo "链接流式发送端..."
	$(CXX) $(CXXFLAGS) -o $@ $< $(STREAM_LIB) $(NETWORK_OBJS) $(LDFLAGS) $(LIBS)
	@echo "✓ 流式发送端编译完成: $@"

$(STREAM_RECEIVER_DEMO): $(BUILD_DIR)/stream_receiver_demo.o $(STREAM_LIB) $(NETWORK_OBJS)
	@echo "链接流式接收端..."
	$(CXX) $(CXXFLAGS) -o $@ $< $(STREAM_LIB) $(NETWORK_OBJS) $(LDFLAGS) $(LIBS) $(SDL2_LIBS)
	@echo "✓ 流式接收端编译完成: $@"

# 构建 network 模块
.PHONY: build-network
build-network:
	@echo "构建 network 模块..."
	@$(MAKE) -C ../network all

check-deps:
	@echo "检查 FFmpeg 依赖..."
	@pkg-config --exists libavcodec 2>/dev/null || \
		(test -d "$$(brew --prefix ffmpeg 2>/dev/null)/include" 2>/dev/null) || \
		{ echo "错误: 未找到 FFmpeg (尝试: brew install ffmpeg)"; exit 1; }
	@echo "✓ FFmpeg 检查通过"

.PHONY: check-sdl2
check-sdl2:
	@echo "检查 SDL2 依赖..."
	@pkg-config --exists sdl2 2>/dev/null || \
		(test -d "$$(brew --prefix sdl2 2>/dev/null)/include" 2>/dev/null) || \
		{ echo "错误: 未找到 SDL2 (尝试: brew install sdl2)"; exit 1; }
	@echo "✓ SDL2 检查通过"

clean:
	@echo "清理 av_codec 构建文件..."
	rm -rf $(BUILD_DIR)
	@echo "✓ 清理完成"

# 运行
.PHONY: run-sender run-receiver
run-sender: demo
	@echo "用法: $(SENDER_DEMO) <媒体文件> <服务器地址> <端口>"
	@echo "示例: $(SENDER_DEMO) video.mp4 127.0.0.1 9000"

run-receiver: demo
	@echo "用法: $(RECEIVER_DEMO) <端口> <输出文件>"
	@echo "示例: $(RECEIVER_DEMO) 9000 output.mp4"

# 测试说明
.PHONY: test
test: demo
	@echo ""
	@echo "=========================================="
	@echo "基础音视频传输测试（无FEC）："
	@echo "  终端1: $(RECEIVER_DEMO) 9000 output.mp4"
	@echo "  终端2: $(SENDER_DEMO) input.mp4 127.0.0.1 9000"
	@echo "=========================================="

# 帮助
.PHONY: help
help:
	@echo "av_codec 模块编译系统"
	@echo ""
	@echo "目标:"
	@echo "  make all         - 编译 av_codec 库"
	@echo "  make demo        - 编译文件传输 demo（无FEC）"
	@echo "  make stream-demo - 编译实时视频流 demo（无FEC）"
	@echo "  make stream-lib  - 编译流处理库"
	@echo "  make clean       - 清理构建文件"
	@echo "  make test        - 显示测试说明"
	@echo "  make help        - 显示此帮助"

# 显示配置
.PHONY: info
info:
	@echo "FFmpeg CFLAGS: $(FFMPEG_CFLAGS)"
	@echo "FFmpeg LIBS: $(FFMPEG_LIBS)"
	@echo "INCLUDES: $(INCLUDES)"
