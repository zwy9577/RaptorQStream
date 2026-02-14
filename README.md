# RaptorQ FEC 数据传输系统

基于 RaptorQ FEC 的可靠 UDP 数据传输系统，支持音视频文件传输和实时视频流传输。

## 功能特性

- ✅ **RaptorQ FEC 编码**: 前向纠错，容忍丢包
- ✅ **多线程架构**: 基于 libevent 的高性能事件循环
- ✅ **异步处理**: 非阻塞发送和接收
- ✅ **流管理**: 支持多数据流并发传输
- ✅ **自动解码**: 收到足够符号后自动恢复数据
- ✅ **音视频文件传输**: 支持 MP4、MKV、MOV 等格式
- ✅ **实时视频流**: 摄像头/屏幕采集 + SDL2 实时显示

## 系统架构

### 文件传输模式
```
发送端                              接收端
┌─────────────────┐                ┌─────────────────┐
│ 媒体文件        │                │ UDP 接收        │
│      ↓          │                │      ↓          │
│ MediaReader     │                │ RaptorQ 解码    │
│      ↓          │      UDP       │      ↓          │
│ RaptorQ 编码    │ ─────────────→ │ MediaWriter     │
│      ↓          │                │      ↓          │
│ UDP 发送        │                │ 输出文件        │
└─────────────────┘                └─────────────────┘
```

### 实时流模式
```
发送端                              接收端
┌─────────────────┐                ┌─────────────────┐
│ 摄像头/屏幕     │                │ UDP 接收        │
│      ↓          │                │      ↓          │
│ H.264 编码      │                │ RaptorQ 解码    │
│      ↓          │      UDP       │      ↓          │
│ RaptorQ 编码    │ ─────────────→ │ H.264 解码      │
│      ↓          │                │      ↓          │
│ UDP 发送        │                │ SDL2 显示       │
└─────────────────┘                └─────────────────┘
```

## 模块组成

| 目录/文件 | 说明 |
|-----------|------|
| `sender_demo.cpp` | 基础数据发送 demo |
| `receiver_demo.cpp` | 基础数据接收 demo |
| `av_sender_demo.cpp` | 音视频文件发送 demo（带FEC） |
| `av_receiver_demo.cpp` | 音视频文件接收 demo（带FEC） |
| `stream_sender_demo.cpp` | 实时视频流发送 demo（带FEC） |
| `stream_receiver_demo.cpp` | 实时视频流接收 demo（带FEC） |
| `event_base/` | 事件循环模块 |
| `network/` | UDP 网络模块 |
| `pack/` | RaptorQ FEC 封装 |
| `av_codec/` | 音视频编解码模块 |

## 依赖安装

```bash
# macOS
brew install libevent ffmpeg sdl2

# Ubuntu/Debian
sudo apt-get install libevent-dev libavcodec-dev libavformat-dev \
    libswscale-dev libswresample-dev libavutil-dev libavdevice-dev libsdl2-dev
```

## 编译

```bash
# 编译基础数据传输
make all

# 编译音视频文件传输（需要 FFmpeg）
make av

# 编译实时视频流传输（需要 FFmpeg + SDL2）
make stream

# 编译所有版本
make all-versions

# 查看帮助
make help
```

## 使用方式

### 1. 实时视频流传输（摄像头/屏幕）

**接收端（先启动）：**
```bash
./build/stream_receiver_demo 9000
```

**发送端：**
```bash
# 使用摄像头（默认）
./build/stream_sender_demo 127.0.0.1 9000 -c

# 使用屏幕采集
./build/stream_sender_demo 127.0.0.1 9000 -s

# 使用视频文件/URL 作为输入
./build/stream_sender_demo 127.0.0.1 9000 -u video.mp4
./build/stream_sender_demo 127.0.0.1 9000 -u rtsp://example.com/stream
```

**发送端参数：**
| 参数 | 说明 |
|------|------|
| `-c` | 使用摄像头（默认） |
| `-s` | 使用屏幕采集 |
| `-u <url>` | 使用 URL/文件输入 |
| `-w <width>` | 视频宽度（默认: 1280） |
| `-h <height>` | 视频高度（默认: 720） |
| `-f <fps>` | 帧率（默认: 30） |
| `-r <ratio>` | FEC 修复比例（默认: 0.2） |
| `-b <kbps>` | 比特率 kbps（默认: 2000） |

**接收端参数：**
| 参数 | 说明 |
|------|------|
| `-t <threads>` | 解码线程数（默认: 4） |
| `-v` | 详细模式 |

### 2. 音视频文件传输

**接收端（先启动）：**
```bash
./build/av_receiver_demo 9000 output.mp4
```

**发送端：**
```bash
./build/av_sender_demo input.mp4 127.0.0.1 9000
```

**发送端参数：**
| 参数 | 说明 |
|------|------|
| `-s <size>` | RaptorQ 符号大小（默认: 1024） |
| `-r <ratio>` | FEC 修复比例（默认: 0.2） |
| `-t <threads>` | 编码线程数（默认: 4） |

**接收端参数：**
| 参数 | 说明 |
|------|------|
| `-t <threads>` | 解码线程数（默认: 4） |
| `-v` | 详细模式 |

### 3. 基础数据传输

```bash
# 接收端
./build/receiver_demo 9000

# 发送端
./build/sender_demo 127.0.0.1 9000 -n 10 -r 0.2
```

## 快速测试

### 测试实时视频流
```bash
# 终端1 - 接收端（会弹出显示窗口）
./build/stream_receiver_demo 9000

# 终端2 - 发送端（摄像头）
./build/stream_sender_demo 127.0.0.1 9000 -c -w 640 -h 480 -f 15

# 或使用视频文件测试
./build/stream_sender_demo 127.0.0.1 9000 -u test.mov
```

### 测试文件传输
```bash
# 终端1 - 接收端
./build/av_receiver_demo 9000 output.mp4

# 终端2 - 发送端
./build/av_sender_demo input.mp4 127.0.0.1 9000 -r 0.2
```

## 特性说明

### 文件传输特性
- **分片传输**：大于 1400 字节的包自动分片
- **缓冲排序**：接收的包先缓存，完成后排序写入
- **结束标记**：自动发送结束标记，接收端自动完成文件
- **编码器兼容**：保留 codec_tag，确保播放器兼容

### 实时流特性
- **低延迟**：H.264 baseline + zerolatency 编码
- **错误容忍**：采集错误自动重试
- **实时显示**：SDL2 硬件加速渲染
- **帧缓冲**：接收端帧缓冲避免卡顿

### 支持的格式
- **输入**：MP4, MKV, AVI, MOV, MP3, WAV, RTSP, RTMP 等
- **输出**：MP4, MKV, MOV 等
- **编码**：H.264, H.265/HEVC, VP9, AAC, MP3 等

## 目录结构

```
RaptorQStream/
├── Makefile                    # 主 Makefile
├── README.md                   # 本文件
├── common.h                    # 公共头文件
│
├── sender.h/cpp                # RaptorQ 发送器
├── send_center.h/cpp           # 发送中心
├── sender_demo.cpp             # 基础数据发送 demo
│
├── receiver.h/cpp              # RaptorQ 接收器
├── receiver_center.h/cpp       # 接收中心
├── receiver_demo.cpp           # 基础数据接收 demo
│
├── av_sender_demo.cpp          # 音视频文件发送（带FEC）
├── av_receiver_demo.cpp        # 音视频文件接收（带FEC）
│
├── stream_sender_demo.cpp      # 实时视频流发送（带FEC）
├── stream_receiver_demo.cpp    # 实时视频流接收（带FEC）
│
├── event_base/                 # 事件循环模块
│   ├── event_loop.h/cpp
│   └── event_queue.h
│
├── network/                    # 网络模块
│   ├── network_server.h/cpp
│   └── network_client.h/cpp
│
├── pack/                       # RaptorQ FEC 封装
│   └── rq_pack.h/cpp
│
├── av_codec/                   # 音视频编解码模块
│   ├── av_codec.h/cpp          # 媒体读写
│   ├── av_sender.h/cpp         # 音视频发送器
│   ├── av_receiver.h/cpp       # 音视频接收器
│   ├── stream_source.h/cpp     # 视频采集（摄像头/屏幕）
│   ├── stream_display.h/cpp    # 视频显示（SDL2）
│   ├── av_sender_demo.cpp      # 基础版发送 demo（无FEC）
│   └── av_receiver_demo.cpp    # 基础版接收 demo（无FEC）
│
└── build/                      # 编译输出
    ├── sender_demo             # 基础数据发送端
    ├── receiver_demo           # 基础数据接收端
    ├── av_sender_demo          # 音视频文件发送端
    ├── av_receiver_demo        # 音视频文件接收端
    ├── stream_sender_demo      # 实时视频流发送端
    └── stream_receiver_demo    # 实时视频流接收端
```

## 故障排查

### 问题1: 实时流黑屏
- 检查发送端是否显示 "编码器 extradata 大小: xx 字节"
- 检查接收端是否显示 "解码器 extradata 已设置"
- 确保 extradata 不为空（包含 SPS/PPS）

### 问题2: 采集很快停止
- 检查摄像头权限（macOS: 系统偏好设置 → 安全性与隐私 → 摄像头）
- 尝试用视频文件代替摄像头测试：`-u video.mp4`
- 查看是否有 "采集错误" 相关输出

### 问题3: 音视频文件无法播放
- 确保接收端收到结束标记并完成文件
- 使用 `ffprobe output.mp4` 检查文件完整性
- 检查文件大小是否接近原始文件

### 问题4: 找不到依赖库
```bash
# macOS
brew install libevent ffmpeg sdl2

# Ubuntu
sudo apt-get install libevent-dev libavcodec-dev libavformat-dev \
    libswscale-dev libswresample-dev libavutil-dev libavdevice-dev libsdl2-dev
```

### 问题5: 接收端无法收到数据
- 检查防火墙设置
- 确认端口未被占用：`lsof -i :9000`
- 使用 `127.0.0.1` 进行本地测试

## 性能优化

| 参数 | 建议值 | 说明 |
|------|--------|------|
| 符号大小 | 1024-2048 字节 | 较大的符号有更好的性能 |
| 线程数 | CPU 核心数 × 1-2 | 根据 CPU 核心数调整 |
| FEC 冗余 | 10%-30% | 根据网络丢包率调整 |
| 视频分辨率 | 1280×720 | 平衡质量和带宽 |
| 视频帧率 | 15-30 fps | 根据带宽调整 |
| 比特率 | 1000-4000 kbps | 根据分辨率和网络调整 |

## 清理

```bash
# 清理编译文件
make clean

# 深度清理（包括子模块）
make distclean
```

## License

MIT
