# 音视频编解码模块 (av_codec)

本模块提供完整的音视频处理功能：
- 音视频编解码（使用 FFmpeg）
- 基础网络传输（使用 network 模块）
- 支持大文件分片传输
- 自动处理结束标记
- **实时视频流采集和显示（使用 SDL2）**

## 模块组成

| 文件 | 说明 |
|------|------|
| `av_codec.h/cpp` | 核心编解码：MediaReader、MediaWriter、MediaPacket |
| `av_sender.h/cpp` | 音视频发送器（文件传输，使用 network/UDPClient） |
| `av_receiver.h/cpp` | 音视频接收器（文件传输，使用 network/UDPServer） |
| `stream_source.h/cpp` | 视频采集（摄像头/屏幕/URL） |
| `stream_display.h/cpp` | 视频显示（SDL2 渲染） |
| `av_sender_demo.cpp` | 文件发送 demo（无FEC） |
| `av_receiver_demo.cpp` | 文件接收 demo（无FEC） |
| `stream_sender_demo.cpp` | 实时流发送 demo（无FEC） |
| `stream_receiver_demo.cpp` | 实时流接收 demo（无FEC） |

## 依赖

```bash
# macOS
brew install ffmpeg sdl2

# Ubuntu/Debian
sudo apt install libavcodec-dev libavformat-dev libswscale-dev \
    libswresample-dev libavutil-dev libavdevice-dev libsdl2-dev
```

## 编译

```bash
cd av_codec

# 编译核心库
make all

# 编译文件传输 demo
make demo

# 编译实时流 demo（需要 SDL2）
make stream-demo
```

## 实时视频流 Demo

### 快速开始

```bash
# 终端1 - 接收端（会弹出显示窗口）
./build/stream_receiver_demo 9000

# 终端2 - 发送端（使用摄像头）
./build/stream_sender_demo 127.0.0.1 9000 -c

# 或使用视频文件
./build/stream_sender_demo 127.0.0.1 9000 -u video.mp4
```

### 发送端参数

```
./build/stream_sender_demo <地址> <端口> [选项]
  -c              使用摄像头（默认）
  -s              使用屏幕采集
  -u <url>        使用 URL/文件输入
  -w <width>      视频宽度（默认: 640）
  -h <height>     视频高度（默认: 480）
  -f <fps>        帧率（默认: 15）
```

### 接收端参数

```
./build/stream_receiver_demo <端口>
```

### 数据流

```
发送端:
[摄像头/屏幕/URL] -> StreamSource -> H.264编码 -> UDP分片 -> 网络

接收端:
网络 -> UDP重组 -> H.264解码 -> StreamDisplay -> SDL2渲染
```

## 文件传输 Demo

### 快速开始

```bash
# 终端1 - 接收端
./build/av_receiver_demo 9000 output.mp4

# 终端2 - 发送端
./build/av_sender_demo input.mp4 127.0.0.1 9000
```

### 特性

- **分片传输**：大于 1400 字节的包自动分片发送
- **缓冲模式**：接收的包先缓存，`finalize()` 时排序写入
- **结束标记**：发送端发送完成后自动发送 `END_OF_STREAM` 标记
- **编码器标签**：正确传递 `codec_tag`，确保播放器兼容

## API 使用

### StreamSource - 视频采集

```cpp
#include "stream_source.h"
using namespace AVCodecModule;

StreamSource source;

// 打开摄像头
source.openCamera(0, 640, 480, 30);  // 设备索引, 宽, 高, 帧率

// 或打开屏幕采集
source.openScreen("0", 30);

// 或打开 URL/文件
source.openURL("rtsp://example.com/stream");
source.openURL("video.mp4");

// 设置帧回调
source.setFrameCallback([](const VideoFrame& frame) {
    // frame.data - H.264 编码数据
    // frame.pts - 时间戳
    // frame.is_key_frame - 是否关键帧
    // 发送或处理帧...
});

// 开始采集
source.start();

// 等待或处理其他事情...

// 停止采集
source.stop();
source.close();
```

### StreamDisplay - 视频显示

```cpp
#include "stream_display.h"

// 同步显示
StreamDisplay display;
display.initialize(width, height, "Window Title");

// 设置解码器参数（SPS/PPS）
display.setExtradata(extradata);

// 显示帧
display.displayFrame(frame);

// 处理 SDL 事件
while (!display.isClosed()) {
    display.processEvents();
}

display.close();
```

```cpp
// 异步显示（带帧缓冲）
StreamDisplayAsync display;
display.initialize(stream_info, "Video Stream");
display.start();

// 推送帧（线程安全）
display.pushFrame(frame);

// 运行显示循环（阻塞，需在主线程调用）
display.runLoop();

display.stop();
```

### MediaReader - 读取媒体文件

```cpp
#include "av_codec.h"

MediaReader reader;
reader.open("input.mp4");

// 获取媒体信息
const MediaInfo& info = reader.getMediaInfo();

// 读取数据包
MediaPacket packet;
while (reader.readPacket(packet)) {
    // 处理 packet...
}

reader.close();
```

### MediaWriter - 写入媒体文件

```cpp
MediaWriter writer;

// 使用媒体头初始化
writer.initialize(header);
writer.open("output.mp4");

// 写入数据包（缓冲模式）
writer.writePacket(packet);

// 完成写入（排序并写入所有缓冲的包）
writer.finalize();
writer.close();
```

## 与 RaptorQ FEC 结合

本模块可以与外层的 RaptorQ FEC 模块结合使用：

```
带FEC版本（外层 demo）:
  [av_codec] -> [RaptorQ 编码] -> [network] -> [RaptorQ 解码] -> [av_codec]

基础版本（本模块 demo）:
  [av_codec] -> [network] -> [av_codec]
```

外层 FEC demo 位于项目根目录：
- `build/av_sender_demo` - 文件传输（带 FEC）
- `build/av_receiver_demo` - 文件接收（带 FEC）
- `build/stream_sender_demo` - 实时流发送（带 FEC）
- `build/stream_receiver_demo` - 实时流接收（带 FEC）

编译带 FEC 版本：
```bash
cd ..
make av      # 文件传输版
make stream  # 实时流版
```

## 支持的格式

- **输入**：MP4, MKV, AVI, MOV, MP3, WAV, RTSP, RTMP 等
- **输出**：MP4, MKV, MOV 等
- **编码**：H.264, H.265/HEVC, VP9, AAC, MP3 等
- **采集**：摄像头、屏幕、网络流

## 注意事项

1. **接收端先启动**：确保接收端在发送端之前启动
2. **端口一致**：发送端和接收端使用相同端口
3. **摄像头权限**：macOS 需要在系统偏好设置中允许摄像头访问
4. **分辨率帧率**：基础版本建议使用较低的分辨率和帧率（如 640x480@15fps）
5. **SDL 主线程**：SDL2 渲染必须在主线程调用

## 故障排查

### 实时流黑屏
- 检查发送端是否显示 "编码器 extradata 大小: xx 字节"
- 确保 extradata 不为空（包含 H.264 SPS/PPS）

### 采集很快停止
- 检查摄像头权限
- 查看 "采集错误" 相关输出
- 尝试用视频文件代替：`-u video.mp4`

### 视频卡顿
- 降低分辨率：`-w 320 -h 240`
- 降低帧率：`-f 10`
- 检查网络带宽
