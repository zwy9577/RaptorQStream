#pragma once

#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <thread>
#include <memory>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavdevice/avdevice.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
#include <libavutil/time.h>
}

namespace AVCodecModule {

/**
 * 视频帧数据
 */
struct VideoFrame {
    std::vector<uint8_t> data;      // 编码后的数据
    int64_t pts;                     // 显示时间戳
    int64_t dts;                     // 解码时间戳
    bool is_key_frame;               // 是否关键帧
    uint32_t width;                  // 宽度
    uint32_t height;                 // 高度
    uint32_t index;                  // 帧序号
};

/**
 * 流信息
 */
struct StreamInfo {
    int width = 0;
    int height = 0;
    int fps = 30;
    AVCodecID codec_id = AV_CODEC_ID_H264;
    int64_t bit_rate = 2000000;      // 2 Mbps
    
    // 编码器参数（用于传输给接收端）
    std::vector<uint8_t> extradata;
};

/**
 * StreamSource - 视频流采集源
 * 支持摄像头、屏幕采集、RTSP/RTMP 流输入
 */
class StreamSource {
public:
    // 源类型
    enum class SourceType {
        CAMERA,         // 摄像头
        SCREEN,         // 屏幕采集
        URL,            // RTSP/RTMP/文件 URL
    };
    
    // 帧回调
    using FrameCallback = std::function<void(const VideoFrame& frame)>;
    
public:
    StreamSource();
    ~StreamSource();
    
    /**
     * 打开摄像头
     * @param device_index 摄像头索引（0 = 默认摄像头）
     * @param width 期望宽度（0 = 默认）
     * @param height 期望高度（0 = 默认）
     * @param fps 帧率（0 = 默认）
     */
    bool openCamera(int device_index = 0, int width = 1280, int height = 720, int fps = 30);
    
    /**
     * 打开屏幕采集
     * @param display_id 显示器ID（macOS: "0", Linux: ":0.0"）
     * @param fps 帧率
     */
    bool openScreen(const std::string& display_id = "0", int fps = 30);
    
    /**
     * 打开 URL（RTSP/RTMP/文件）
     */
    bool openURL(const std::string& url);
    
    /**
     * 关闭源
     */
    void close();
    
    /**
     * 设置帧回调
     */
    void setFrameCallback(FrameCallback callback);
    
    /**
     * 开始采集（启动后台线程）
     */
    bool start();
    
    /**
     * 停止采集
     */
    void stop();
    
    /**
     * 获取流信息
     */
    const StreamInfo& getStreamInfo() const { return stream_info_; }
    
    /**
     * 是否正在运行
     */
    bool isRunning() const { return running_; }
    
    /**
     * 获取帧计数
     */
    uint64_t getFrameCount() const { return frame_count_; }
    
private:
    bool initEncoder();
    void captureLoop();
    bool encodeFrame(AVFrame* frame, VideoFrame& out_frame);
    
private:
    SourceType source_type_;
    StreamInfo stream_info_;
    
    // FFmpeg 输入
    AVFormatContext* input_ctx_ = nullptr;
    AVCodecContext* decoder_ctx_ = nullptr;
    int video_stream_index_ = -1;
    
    // FFmpeg 编码器（重新编码为 H.264）
    AVCodecContext* encoder_ctx_ = nullptr;
    SwsContext* sws_ctx_ = nullptr;
    AVFrame* scaled_frame_ = nullptr;
    
    // 运行状态
    std::atomic<bool> running_{false};
    std::thread capture_thread_;
    FrameCallback frame_callback_;
    
    uint64_t frame_count_ = 0;
    int64_t start_time_ = 0;
};

} // namespace AVCodecModule
