#pragma once

#include "stream_source.h"
#include <string>
#include <vector>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <thread>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
}

// SDL2 前向声明
struct SDL_Window;
struct SDL_Renderer;
struct SDL_Texture;

namespace AVCodecModule {

/**
 * StreamDisplay - 实时视频显示
 * 使用 SDL2 渲染视频帧
 */
class StreamDisplay {
public:
    StreamDisplay();
    ~StreamDisplay();
    
    /**
     * 初始化显示（使用流信息）
     * @param info 视频流信息
     * @param title 窗口标题
     */
    bool initialize(const StreamInfo& info, const std::string& title = "Video Stream");
    
    /**
     * 直接初始化（指定分辨率）
     */
    bool initialize(int width, int height, const std::string& title = "Video Stream");
    
    /**
     * 设置解码器参数（extradata）
     */
    void setExtradata(const std::vector<uint8_t>& extradata);
    
    /**
     * 显示一帧（接收编码后的数据，解码并显示）
     * @param frame 视频帧
     */
    bool displayFrame(const VideoFrame& frame);
    
    /**
     * 关闭显示
     */
    void close();
    
    /**
     * 处理事件（需要在主线程调用）
     * @return false 如果收到退出事件
     */
    bool processEvents();
    
    /**
     * 是否已关闭
     */
    bool isClosed() const { return closed_; }
    
    /**
     * 获取显示帧数
     */
    uint64_t getDisplayedFrames() const { return displayed_frames_; }
    
private:
    bool initDecoder(const StreamInfo& info);
    bool initSDL(int width, int height, const std::string& title);
    void renderFrame(AVFrame* frame);
    
private:
    int width_ = 0;
    int height_ = 0;
    
    // FFmpeg 解码器
    AVCodecContext* decoder_ctx_ = nullptr;
    SwsContext* sws_ctx_ = nullptr;
    AVFrame* rgb_frame_ = nullptr;
    std::vector<uint8_t> extradata_;
    
    // SDL2
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* texture_ = nullptr;
    
    std::atomic<bool> closed_{false};
    uint64_t displayed_frames_ = 0;
};

/**
 * StreamDisplayAsync - 异步视频显示（带帧缓冲）
 * 使用后台线程处理解码和显示
 */
class StreamDisplayAsync {
public:
    StreamDisplayAsync();
    ~StreamDisplayAsync();
    
    /**
     * 初始化
     */
    bool initialize(const StreamInfo& info, const std::string& title = "Video Stream");
    
    /**
     * 设置解码器参数
     */
    void setExtradata(const std::vector<uint8_t>& extradata);
    
    /**
     * 推送帧到显示队列
     */
    void pushFrame(const VideoFrame& frame);
    
    /**
     * 开始显示（启动后台线程）
     * 注意：SDL 必须在主线程初始化，所以这个函数需要在主线程调用
     */
    bool start();
    
    /**
     * 停止显示
     */
    void stop();
    
    /**
     * 运行显示循环（阻塞，需要在主线程调用）
     */
    void runLoop();
    
    /**
     * 是否正在运行
     */
    bool isRunning() const { return running_; }
    
    /**
     * 获取显示帧数
     */
    uint64_t getDisplayedFrames() const { return display_.getDisplayedFrames(); }
    
    /**
     * 获取缓冲区大小
     */
    size_t getBufferSize() const;
    
private:
    StreamDisplay display_;
    StreamInfo info_;
    
    std::queue<VideoFrame> frame_queue_;
    mutable std::mutex queue_mutex_;
    std::condition_variable queue_cv_;
    
    std::atomic<bool> running_{false};
    static const size_t kMaxQueueSize = 30;  // 最大缓冲帧数
};

} // namespace AVCodecModule
