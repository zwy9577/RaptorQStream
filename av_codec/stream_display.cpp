#include "stream_display.h"
#include <iostream>
#include <SDL2/SDL.h>

extern "C" {
#include <libavutil/imgutils.h>
}

namespace AVCodecModule {

// ==================== StreamDisplay ====================

StreamDisplay::StreamDisplay() = default;

StreamDisplay::~StreamDisplay() {
    close();
}

bool StreamDisplay::initialize(const StreamInfo& info, const std::string& title) {
    if (!initDecoder(info)) {
        return false;
    }
    
    width_ = info.width;
    height_ = info.height;
    
    return initSDL(info.width, info.height, title);
}

bool StreamDisplay::initialize(int width, int height, const std::string& title) {
    StreamInfo info;
    info.width = width;
    info.height = height;
    info.codec_id = AV_CODEC_ID_H264;
    
    return initialize(info, title);
}

void StreamDisplay::setExtradata(const std::vector<uint8_t>& extradata) {
    extradata_ = extradata;
}

bool StreamDisplay::initDecoder(const StreamInfo& info) {
    const AVCodec* decoder = avcodec_find_decoder(info.codec_id);
    if (!decoder) {
        std::cerr << "找不到解码器" << std::endl;
        return false;
    }
    
    decoder_ctx_ = avcodec_alloc_context3(decoder);
    decoder_ctx_->width = info.width;
    decoder_ctx_->height = info.height;
    decoder_ctx_->pix_fmt = AV_PIX_FMT_YUV420P;
    
    // 设置 extradata（SPS/PPS）- 关键！
    std::vector<uint8_t> extra = info.extradata.empty() ? extradata_ : info.extradata;
    if (!extra.empty()) {
        decoder_ctx_->extradata_size = static_cast<int>(extra.size());
        decoder_ctx_->extradata = (uint8_t*)av_malloc(extra.size() + AV_INPUT_BUFFER_PADDING_SIZE);
        memcpy(decoder_ctx_->extradata, extra.data(), extra.size());
        memset(decoder_ctx_->extradata + extra.size(), 0, AV_INPUT_BUFFER_PADDING_SIZE);
        std::cout << "解码器 extradata 已设置: " << extra.size() << " 字节" << std::endl;
    } else {
        std::cerr << "警告: 没有 extradata (SPS/PPS)，解码可能失败" << std::endl;
    }
    
    // 低延迟设置
    decoder_ctx_->flags |= AV_CODEC_FLAG_LOW_DELAY;
    decoder_ctx_->flags2 |= AV_CODEC_FLAG2_FAST;
    
    // 允许错误容忍
    decoder_ctx_->err_recognition = 0;
    decoder_ctx_->error_concealment = FF_EC_GUESS_MVS | FF_EC_DEBLOCK;
    
    if (avcodec_open2(decoder_ctx_, decoder, nullptr) < 0) {
        std::cerr << "无法打开解码器" << std::endl;
        return false;
    }
    
    std::cout << "解码器已初始化: " << avcodec_get_name(info.codec_id) 
              << " " << info.width << "x" << info.height << std::endl;
    return true;
}

bool StreamDisplay::initSDL(int width, int height, const std::string& title) {
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        std::cerr << "SDL 初始化失败: " << SDL_GetError() << std::endl;
        return false;
    }
    
    window_ = SDL_CreateWindow(
        title.c_str(),
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        width, height,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE
    );
    
    if (!window_) {
        std::cerr << "无法创建窗口: " << SDL_GetError() << std::endl;
        return false;
    }
    
    renderer_ = SDL_CreateRenderer(window_, -1, 
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    
    if (!renderer_) {
        std::cerr << "无法创建渲染器: " << SDL_GetError() << std::endl;
        return false;
    }
    
    texture_ = SDL_CreateTexture(
        renderer_,
        SDL_PIXELFORMAT_YV12,
        SDL_TEXTUREACCESS_STREAMING,
        width, height
    );
    
    if (!texture_) {
        std::cerr << "无法创建纹理: " << SDL_GetError() << std::endl;
        return false;
    }
    
    // 创建缩放上下文（YUV420P -> YV12）
    sws_ctx_ = sws_getContext(
        width, height, AV_PIX_FMT_YUV420P,
        width, height, AV_PIX_FMT_YUV420P,
        SWS_BILINEAR, nullptr, nullptr, nullptr
    );
    
    std::cout << "显示窗口已创建: " << width << "x" << height << std::endl;
    
    closed_ = false;
    return true;
}

bool StreamDisplay::displayFrame(const VideoFrame& frame) {
    if (closed_ || !decoder_ctx_) {
        return false;
    }
    
    // 创建 AVPacket
    AVPacket* pkt = av_packet_alloc();
    pkt->data = const_cast<uint8_t*>(frame.data.data());
    pkt->size = static_cast<int>(frame.data.size());
    pkt->pts = frame.pts;
    pkt->dts = frame.dts;
    if (frame.is_key_frame) {
        pkt->flags |= AV_PKT_FLAG_KEY;
    }
    
    // 发送到解码器
    int ret = avcodec_send_packet(decoder_ctx_, pkt);
    av_packet_free(&pkt);
    
    if (ret < 0) {
        return false;
    }
    
    // 接收解码后的帧
    AVFrame* decoded_frame = av_frame_alloc();
    ret = avcodec_receive_frame(decoder_ctx_, decoded_frame);
    
    if (ret == 0) {
        renderFrame(decoded_frame);
        displayed_frames_++;
    }
    
    av_frame_free(&decoded_frame);
    return ret == 0;
}

void StreamDisplay::renderFrame(AVFrame* frame) {
    if (!texture_ || !renderer_) return;
    
    // 更新纹理（YUV420P）
    SDL_UpdateYUVTexture(
        texture_, nullptr,
        frame->data[0], frame->linesize[0],  // Y
        frame->data[1], frame->linesize[1],  // U
        frame->data[2], frame->linesize[2]   // V
    );
    
    SDL_RenderClear(renderer_);
    SDL_RenderCopy(renderer_, texture_, nullptr, nullptr);
    SDL_RenderPresent(renderer_);
}

bool StreamDisplay::processEvents() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_QUIT:
                closed_ = true;
                return false;
            
            case SDL_KEYDOWN:
                if (event.key.keysym.sym == SDLK_ESCAPE ||
                    event.key.keysym.sym == SDLK_q) {
                    closed_ = true;
                    return false;
                }
                break;
            
            case SDL_WINDOWEVENT:
                if (event.window.event == SDL_WINDOWEVENT_CLOSE) {
                    closed_ = true;
                    return false;
                }
                break;
        }
    }
    return true;
}

void StreamDisplay::close() {
    closed_ = true;
    
    if (sws_ctx_) {
        sws_freeContext(sws_ctx_);
        sws_ctx_ = nullptr;
    }
    
    if (rgb_frame_) {
        av_frame_free(&rgb_frame_);
        rgb_frame_ = nullptr;
    }
    
    if (decoder_ctx_) {
        avcodec_free_context(&decoder_ctx_);
        decoder_ctx_ = nullptr;
    }
    
    if (texture_) {
        SDL_DestroyTexture(texture_);
        texture_ = nullptr;
    }
    
    if (renderer_) {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    
    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    
    SDL_Quit();
}

// ==================== StreamDisplayAsync ====================

StreamDisplayAsync::StreamDisplayAsync() = default;

StreamDisplayAsync::~StreamDisplayAsync() {
    stop();
}

bool StreamDisplayAsync::initialize(const StreamInfo& info, const std::string& title) {
    info_ = info;
    return display_.initialize(info, title);
}

void StreamDisplayAsync::setExtradata(const std::vector<uint8_t>& extradata) {
    display_.setExtradata(extradata);
}

void StreamDisplayAsync::pushFrame(const VideoFrame& frame) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    
    // 如果队列满了，丢弃旧帧
    while (frame_queue_.size() >= kMaxQueueSize) {
        frame_queue_.pop();
    }
    
    frame_queue_.push(frame);
    queue_cv_.notify_one();
}

bool StreamDisplayAsync::start() {
    if (running_) return true;
    
    running_ = true;
    return true;
}

void StreamDisplayAsync::stop() {
    running_ = false;
    queue_cv_.notify_all();
}

void StreamDisplayAsync::runLoop() {
    running_ = true;
    
    while (running_ && !display_.isClosed()) {
        // 处理 SDL 事件
        if (!display_.processEvents()) {
            break;
        }
        
        // 获取并显示帧
        VideoFrame frame;
        bool has_frame = false;
        
        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            if (queue_cv_.wait_for(lock, std::chrono::milliseconds(10),
                                   [this] { return !frame_queue_.empty() || !running_; })) {
                if (!frame_queue_.empty()) {
                    frame = std::move(frame_queue_.front());
                    frame_queue_.pop();
                    has_frame = true;
                }
            }
        }
        
        if (has_frame) {
            display_.displayFrame(frame);
        }
    }
    
    running_ = false;
}

size_t StreamDisplayAsync::getBufferSize() const {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    return frame_queue_.size();
}

} // namespace AVCodecModule
