#include "stream_source.h"
#include <iostream>
#include <future>

namespace AVCodecModule {

StreamSource::StreamSource() {
    // 注册设备（摄像头、屏幕采集等）
    avdevice_register_all();
}

StreamSource::~StreamSource() {
    close();
}

bool StreamSource::openCamera(int device_index, int width, int height, int fps) {
    close();
    
    source_type_ = SourceType::CAMERA;
    
    // 获取输入格式
#ifdef __APPLE__
    const AVInputFormat* input_format = av_find_input_format("avfoundation");
    // macOS AVFoundation: "设备索引" 或 "设备名称"
    // "0" = 默认摄像头, "1" = 屏幕
    std::string device_name = std::to_string(device_index);
#elif __linux__
    const AVInputFormat* input_format = av_find_input_format("v4l2");
    std::string device_name = "/dev/video" + std::to_string(device_index);
#else
    const AVInputFormat* input_format = av_find_input_format("dshow");
    std::string device_name = "video=" + std::to_string(device_index);
#endif

    if (!input_format) {
        std::cerr << "找不到输入设备格式" << std::endl;
        return false;
    }
    
    std::cout << "尝试打开摄像头: " << device_name << std::endl;
    
    // 设置选项
    AVDictionary* options = nullptr;
    
#ifdef __APPLE__
    // macOS AVFoundation: 选择支持的分辨率
    std::string video_size;
    if (width <= 640 && height <= 480) {
        video_size = "640x480";
    } else if (width <= 1280 && height <= 720) {
        video_size = "1280x720";
    } else {
        video_size = "1920x1080";
    }
    // 帧率用 30 更稳定
    std::string framerate = "30";
    
    av_dict_set(&options, "video_size", video_size.c_str(), 0);
    av_dict_set(&options, "framerate", framerate.c_str(), 0);
    av_dict_set(&options, "pixel_format", "uyvy422", 0);
    
    std::cout << "请求: " << video_size << " @ " << framerate << " fps" << std::endl;
#else
    std::string video_size = std::to_string(width) + "x" + std::to_string(height);
    std::string framerate = std::to_string(fps);
    av_dict_set(&options, "video_size", video_size.c_str(), 0);
    av_dict_set(&options, "framerate", framerate.c_str(), 0);
#endif
    
    // 打开设备
    input_ctx_ = avformat_alloc_context();
    int ret = avformat_open_input(&input_ctx_, device_name.c_str(), input_format, &options);
    av_dict_free(&options);
    
    if (ret < 0) {
        char err_buf[256];
        av_strerror(ret, err_buf, sizeof(err_buf));
        std::cerr << "无法打开摄像头: " << err_buf << std::endl;
        return false;
    }
    
    // 获取流信息
    if (avformat_find_stream_info(input_ctx_, nullptr) < 0) {
        std::cerr << "无法获取流信息" << std::endl;
        close();
        return false;
    }
    
    // 找到视频流
    for (unsigned int i = 0; i < input_ctx_->nb_streams; i++) {
        if (input_ctx_->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            video_stream_index_ = i;
            break;
        }
    }
    
    if (video_stream_index_ < 0) {
        std::cerr << "找不到视频流" << std::endl;
        close();
        return false;
    }
    
    // 初始化解码器
    AVCodecParameters* codecpar = input_ctx_->streams[video_stream_index_]->codecpar;
    const AVCodec* decoder = avcodec_find_decoder(codecpar->codec_id);
    if (!decoder) {
        std::cerr << "找不到解码器" << std::endl;
        close();
        return false;
    }
    
    decoder_ctx_ = avcodec_alloc_context3(decoder);
    avcodec_parameters_to_context(decoder_ctx_, codecpar);
    
    if (avcodec_open2(decoder_ctx_, decoder, nullptr) < 0) {
        std::cerr << "无法打开解码器" << std::endl;
        close();
        return false;
    }
    
    // 更新流信息
    stream_info_.width = decoder_ctx_->width;
    stream_info_.height = decoder_ctx_->height;
    stream_info_.fps = fps;
    
    std::cout << "摄像头已打开: " << stream_info_.width << "x" << stream_info_.height 
              << " @ " << stream_info_.fps << " fps" << std::endl;
    
    // 初始化编码器
    return initEncoder();
}

bool StreamSource::openScreen(const std::string& display_id, int fps) {
    close();
    
    source_type_ = SourceType::SCREEN;
    
#ifdef __APPLE__
    const AVInputFormat* input_format = av_find_input_format("avfoundation");
    // macOS: "1" = 屏幕, "0" = 摄像头
    std::string device_name = "1:" + display_id;
#elif __linux__
    const AVInputFormat* input_format = av_find_input_format("x11grab");
    std::string device_name = display_id.empty() ? ":0.0" : display_id;
#else
    const AVInputFormat* input_format = av_find_input_format("gdigrab");
    std::string device_name = "desktop";
#endif

    if (!input_format) {
        std::cerr << "找不到屏幕采集格式" << std::endl;
        return false;
    }
    
    AVDictionary* options = nullptr;
    av_dict_set(&options, "framerate", std::to_string(fps).c_str(), 0);
    
#ifdef __APPLE__
    av_dict_set(&options, "capture_cursor", "1", 0);
#endif
    
    input_ctx_ = avformat_alloc_context();
    int ret = avformat_open_input(&input_ctx_, device_name.c_str(), input_format, &options);
    av_dict_free(&options);
    
    if (ret < 0) {
        char err_buf[256];
        av_strerror(ret, err_buf, sizeof(err_buf));
        std::cerr << "无法打开屏幕采集: " << err_buf << std::endl;
        return false;
    }
    
    if (avformat_find_stream_info(input_ctx_, nullptr) < 0) {
        std::cerr << "无法获取流信息" << std::endl;
        close();
        return false;
    }
    
    for (unsigned int i = 0; i < input_ctx_->nb_streams; i++) {
        if (input_ctx_->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            video_stream_index_ = i;
            break;
        }
    }
    
    if (video_stream_index_ < 0) {
        std::cerr << "找不到视频流" << std::endl;
        close();
        return false;
    }
    
    AVCodecParameters* codecpar = input_ctx_->streams[video_stream_index_]->codecpar;
    const AVCodec* decoder = avcodec_find_decoder(codecpar->codec_id);
    decoder_ctx_ = avcodec_alloc_context3(decoder);
    avcodec_parameters_to_context(decoder_ctx_, codecpar);
    avcodec_open2(decoder_ctx_, decoder, nullptr);
    
    stream_info_.width = decoder_ctx_->width;
    stream_info_.height = decoder_ctx_->height;
    stream_info_.fps = fps;
    
    std::cout << "屏幕采集已打开: " << stream_info_.width << "x" << stream_info_.height 
              << " @ " << stream_info_.fps << " fps" << std::endl;
    
    return initEncoder();
}

bool StreamSource::openURL(const std::string& url) {
    close();
    
    source_type_ = SourceType::URL;
    
    AVDictionary* options = nullptr;
    av_dict_set(&options, "rtsp_transport", "tcp", 0);
    av_dict_set(&options, "stimeout", "5000000", 0);
    
    input_ctx_ = avformat_alloc_context();
    int ret = avformat_open_input(&input_ctx_, url.c_str(), nullptr, &options);
    av_dict_free(&options);
    
    if (ret < 0) {
        char err_buf[256];
        av_strerror(ret, err_buf, sizeof(err_buf));
        std::cerr << "无法打开 URL: " << err_buf << std::endl;
        return false;
    }
    
    if (avformat_find_stream_info(input_ctx_, nullptr) < 0) {
        close();
        return false;
    }
    
    for (unsigned int i = 0; i < input_ctx_->nb_streams; i++) {
        if (input_ctx_->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            video_stream_index_ = i;
            break;
        }
    }
    
    if (video_stream_index_ < 0) {
        close();
        return false;
    }
    
    AVCodecParameters* codecpar = input_ctx_->streams[video_stream_index_]->codecpar;
    const AVCodec* decoder = avcodec_find_decoder(codecpar->codec_id);
    decoder_ctx_ = avcodec_alloc_context3(decoder);
    avcodec_parameters_to_context(decoder_ctx_, codecpar);
    avcodec_open2(decoder_ctx_, decoder, nullptr);
    
    stream_info_.width = decoder_ctx_->width;
    stream_info_.height = decoder_ctx_->height;
    
    AVRational fps_r = input_ctx_->streams[video_stream_index_]->avg_frame_rate;
    if (fps_r.num > 0 && fps_r.den > 0) {
        stream_info_.fps = fps_r.num / fps_r.den;
    }
    
    std::cout << "URL已打开: " << stream_info_.width << "x" << stream_info_.height << std::endl;
    
    return initEncoder();
}

bool StreamSource::initEncoder() {
    // 使用 H.264 编码
    const AVCodec* encoder = avcodec_find_encoder(AV_CODEC_ID_H264);
    if (!encoder) {
        std::cerr << "找不到 H.264 编码器" << std::endl;
        return false;
    }
    
    encoder_ctx_ = avcodec_alloc_context3(encoder);
    encoder_ctx_->width = stream_info_.width;
    encoder_ctx_->height = stream_info_.height;
    encoder_ctx_->time_base = AVRational{1, stream_info_.fps};
    encoder_ctx_->framerate = AVRational{stream_info_.fps, 1};
    encoder_ctx_->pix_fmt = AV_PIX_FMT_YUV420P;
    encoder_ctx_->bit_rate = stream_info_.bit_rate;
    encoder_ctx_->gop_size = stream_info_.fps;  // 每秒一个关键帧
    encoder_ctx_->max_b_frames = 0;             // 无 B 帧（低延迟）
    
    // 重要：设置 GLOBAL_HEADER 标志，确保 SPS/PPS 存储在 extradata 中
    encoder_ctx_->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    
    // 低延迟设置
    AVDictionary* opts = nullptr;
    av_dict_set(&opts, "preset", "ultrafast", 0);
    av_dict_set(&opts, "tune", "zerolatency", 0);
    av_dict_set(&opts, "profile", "baseline", 0);
    // 强制生成 SPS/PPS
    av_dict_set(&opts, "x264opts", "repeat-headers=1", 0);
    
    if (avcodec_open2(encoder_ctx_, encoder, &opts) < 0) {
        av_dict_free(&opts);
        std::cerr << "无法打开编码器" << std::endl;
        return false;
    }
    av_dict_free(&opts);
    
    // 保存编码器参数（SPS/PPS）
    if (encoder_ctx_->extradata && encoder_ctx_->extradata_size > 0) {
        stream_info_.extradata.assign(
            encoder_ctx_->extradata,
            encoder_ctx_->extradata + encoder_ctx_->extradata_size
        );
        std::cout << "编码器 extradata 大小: " << stream_info_.extradata.size() << " 字节" << std::endl;
    } else {
        std::cerr << "警告: 编码器未生成 extradata (SPS/PPS)" << std::endl;
    }
    stream_info_.codec_id = AV_CODEC_ID_H264;
    
    // 创建缩放上下文（将输入格式转换为 YUV420P）
    sws_ctx_ = sws_getContext(
        decoder_ctx_->width, decoder_ctx_->height, decoder_ctx_->pix_fmt,
        encoder_ctx_->width, encoder_ctx_->height, encoder_ctx_->pix_fmt,
        SWS_BILINEAR, nullptr, nullptr, nullptr
    );
    
    // 分配缩放后的帧
    scaled_frame_ = av_frame_alloc();
    scaled_frame_->format = encoder_ctx_->pix_fmt;
    scaled_frame_->width = encoder_ctx_->width;
    scaled_frame_->height = encoder_ctx_->height;
    av_frame_get_buffer(scaled_frame_, 0);
    
    std::cout << "编码器已初始化: H.264 " << stream_info_.bit_rate / 1000 << " kbps" << std::endl;
    
    return true;
}

void StreamSource::close() {
    stop();
    
    if (sws_ctx_) {
        sws_freeContext(sws_ctx_);
        sws_ctx_ = nullptr;
    }
    
    if (scaled_frame_) {
        av_frame_free(&scaled_frame_);
        scaled_frame_ = nullptr;
    }
    
    if (encoder_ctx_) {
        avcodec_free_context(&encoder_ctx_);
        encoder_ctx_ = nullptr;
    }
    
    if (decoder_ctx_) {
        avcodec_free_context(&decoder_ctx_);
        decoder_ctx_ = nullptr;
    }
    
    if (input_ctx_) {
        avformat_close_input(&input_ctx_);
        input_ctx_ = nullptr;
    }
    
    video_stream_index_ = -1;
    frame_count_ = 0;
}

void StreamSource::setFrameCallback(FrameCallback callback) {
    frame_callback_ = callback;
}

bool StreamSource::start() {
    if (running_ || !input_ctx_ || !encoder_ctx_) {
        return false;
    }
    
    running_ = true;
    frame_count_ = 0;
    start_time_ = av_gettime();
    
    capture_thread_ = std::thread(&StreamSource::captureLoop, this);
    
    return true;
}

void StreamSource::stop() {
    if (!running_) return;
    
    running_ = false;
    
    // 打断 av_read_frame 的阻塞
    // 通过关闭 input_ctx 的 pb 来触发读取返回错误
    if (input_ctx_ && input_ctx_->pb) {
        // 设置 EOF 标志让 av_read_frame 返回
        input_ctx_->pb->eof_reached = 1;
    }
    
    if (capture_thread_.joinable()) {
        // 设置超时等待
        auto future = std::async(std::launch::async, [this]() {
            if (capture_thread_.joinable()) {
                capture_thread_.join();
            }
        });
        
        // 等待最多 2 秒
        if (future.wait_for(std::chrono::seconds(2)) == std::future_status::timeout) {
            std::cerr << "警告: 采集线程未能在 2 秒内停止" << std::endl;
            // 强制分离线程（不理想，但比无限等待好）
            capture_thread_.detach();
        }
    }
}

void StreamSource::captureLoop() {
    AVPacket* packet = av_packet_alloc();
    AVFrame* frame = av_frame_alloc();
    
    int64_t frame_duration = AV_TIME_BASE / stream_info_.fps;
    int64_t next_frame_time = start_time_;
    int error_count = 0;
    const int max_errors = 50;  // 允许最多50次连续错误
    
    while (running_) {
        // 读取帧
        int ret = av_read_frame(input_ctx_, packet);
        if (ret < 0) {
            if (ret == AVERROR_EOF) {
                // 对于文件输入，EOF 意味着结束
                if (source_type_ == SourceType::URL) {
                    std::cout << "输入流结束" << std::endl;
                    break;
                }
                // 对于摄像头/屏幕采集，继续尝试
                error_count++;
            } else if (ret == AVERROR(EAGAIN)) {
                // 暂时没有数据，继续等待
                av_usleep(1000);  // 等待 1ms
                continue;
            } else {
                // 其他错误
                error_count++;
                if (error_count % 10 == 0) {
                    char err_buf[256];
                    av_strerror(ret, err_buf, sizeof(err_buf));
                    std::cerr << "采集错误 (" << error_count << "): " << err_buf << std::endl;
                }
            }
            
            if (error_count >= max_errors) {
                std::cerr << "连续错误次数过多，停止采集" << std::endl;
                break;
            }
            
            av_usleep(10000);  // 等待 10ms 后重试
            continue;
        }
        
        // 成功读取，重置错误计数
        error_count = 0;
        
        if (packet->stream_index != video_stream_index_) {
            av_packet_unref(packet);
            continue;
        }
        
        // 解码
        ret = avcodec_send_packet(decoder_ctx_, packet);
        av_packet_unref(packet);
        
        if (ret < 0) continue;
        
        while (ret >= 0) {
            ret = avcodec_receive_frame(decoder_ctx_, frame);
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) break;
            if (ret < 0) break;
            
            // 编码帧
            VideoFrame video_frame;
            if (encodeFrame(frame, video_frame)) {
                video_frame.index = static_cast<uint32_t>(frame_count_++);
                video_frame.width = stream_info_.width;
                video_frame.height = stream_info_.height;
                
                if (frame_callback_) {
                    frame_callback_(video_frame);
                }
            }
            
            av_frame_unref(frame);
        }
        
        // 控制帧率
        next_frame_time += frame_duration;
        int64_t now = av_gettime();
        if (next_frame_time > now) {
            av_usleep(static_cast<unsigned int>(next_frame_time - now));
        }
    }
    
    // 刷新编码器
    avcodec_send_frame(encoder_ctx_, nullptr);
    AVPacket* enc_pkt = av_packet_alloc();
    while (avcodec_receive_packet(encoder_ctx_, enc_pkt) >= 0) {
        av_packet_unref(enc_pkt);
    }
    av_packet_free(&enc_pkt);
    
    av_packet_free(&packet);
    av_frame_free(&frame);
    
    std::cout << "采集停止，共 " << frame_count_ << " 帧" << std::endl;
}

bool StreamSource::encodeFrame(AVFrame* frame, VideoFrame& out_frame) {
    // 缩放/转换像素格式
    sws_scale(sws_ctx_,
              frame->data, frame->linesize, 0, decoder_ctx_->height,
              scaled_frame_->data, scaled_frame_->linesize);
    
    scaled_frame_->pts = frame_count_;
    
    // 发送到编码器
    int ret = avcodec_send_frame(encoder_ctx_, scaled_frame_);
    if (ret < 0) return false;
    
    // 接收编码后的数据
    AVPacket* enc_pkt = av_packet_alloc();
    ret = avcodec_receive_packet(encoder_ctx_, enc_pkt);
    
    if (ret == 0) {
        out_frame.data.assign(enc_pkt->data, enc_pkt->data + enc_pkt->size);
        out_frame.pts = enc_pkt->pts;
        out_frame.dts = enc_pkt->dts;
        out_frame.is_key_frame = (enc_pkt->flags & AV_PKT_FLAG_KEY) != 0;
        
        av_packet_free(&enc_pkt);
        return true;
    }
    
    av_packet_free(&enc_pkt);
    return false;
}

} // namespace AVCodecModule
