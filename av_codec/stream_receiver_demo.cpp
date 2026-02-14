/**
 * 视频流接收端 Demo（基础版本，无FEC）
 * 
 * 功能：
 * - UDP 接收
 * - H.264 解码
 * - SDL2 实时显示
 * 
 * 用法：
 *   ./stream_receiver_demo <port>
 */

#include <iostream>
#include <string>
#include <csignal>
#include <atomic>
#include <chrono>
#include <iomanip>
#include <cstring>
#include <map>
#include <mutex>

#include "stream_display.h"
#include "../network/network_server.h"
#include "../network/network_common.h"

using namespace AVCodecModule;

std::atomic<bool> g_should_stop(false);
StreamDisplayAsync* g_display = nullptr;

void signalHandler(int sig) {
    std::cout << "\n收到信号 " << sig << "，正在停止..." << std::endl;
    g_should_stop = true;
    if (g_display) {
        g_display->stop();
    }
}

void printUsage(const char* prog) {
    std::cout << "用法: " << prog << " <port>\n" << std::endl;
}

// 帧重组器
class FrameReassembler {
public:
    struct FragmentInfo {
        std::vector<uint8_t> data;
        bool received = false;
    };
    
    struct PendingFrame {
        uint32_t index;
        int64_t pts;
        bool is_key_frame;
        uint16_t total_fragments;
        std::map<uint16_t, std::vector<uint8_t>> fragments;
        std::chrono::steady_clock::time_point created;
    };
    
    bool addFragment(uint32_t index, int64_t pts, bool is_key, 
                     uint16_t total_frags, uint16_t frag_idx,
                     const uint8_t* data, size_t size) {
        std::lock_guard<std::mutex> lock(mutex_);
        
        auto& frame = pending_frames_[index];
        if (frame.fragments.empty()) {
            frame.index = index;
            frame.pts = pts;
            frame.is_key_frame = is_key;
            frame.total_fragments = total_frags;
            frame.created = std::chrono::steady_clock::now();
        }
        
        frame.fragments[frag_idx].assign(data, data + size);
        
        return frame.fragments.size() == frame.total_fragments;
    }
    
    bool getCompleteFrame(uint32_t index, VideoFrame& out_frame) {
        std::lock_guard<std::mutex> lock(mutex_);
        
        auto it = pending_frames_.find(index);
        if (it == pending_frames_.end()) return false;
        
        auto& frame = it->second;
        if (frame.fragments.size() != frame.total_fragments) return false;
        
        // 组装完整帧
        out_frame.index = frame.index;
        out_frame.pts = frame.pts;
        out_frame.dts = frame.pts;
        out_frame.is_key_frame = frame.is_key_frame;
        out_frame.data.clear();
        
        for (uint16_t i = 0; i < frame.total_fragments; i++) {
            auto frag_it = frame.fragments.find(i);
            if (frag_it == frame.fragments.end()) {
                return false;  // 缺少分片
            }
            out_frame.data.insert(out_frame.data.end(),
                frag_it->second.begin(), frag_it->second.end());
        }
        
        // 清理
        pending_frames_.erase(it);
        return true;
    }
    
    void cleanup(int max_age_ms = 1000) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto now = std::chrono::steady_clock::now();
        
        for (auto it = pending_frames_.begin(); it != pending_frames_.end(); ) {
            auto age = std::chrono::duration_cast<std::chrono::milliseconds>(
                now - it->second.created).count();
            if (age > max_age_ms) {
                it = pending_frames_.erase(it);
            } else {
                ++it;
            }
        }
    }
    
private:
    std::map<uint32_t, PendingFrame> pending_frames_;
    std::mutex mutex_;
};

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }
    
    uint16_t port = static_cast<uint16_t>(std::stoi(argv[1]));
    
    std::cout << "========================================" << std::endl;
    std::cout << "   视频流接收端 Demo (基础版本)" << std::endl;
    std::cout << "   UDP -> StreamDisplay" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "监听端口: " << port << std::endl;
    std::cout << "========================================" << std::endl << std::endl;
    
    // ========== 1. 初始化 UDP 服务器 ==========
    std::cout << "[1] 初始化 UDP 接收器..." << std::endl;
    Network::UDPServer server(port);
    
    // 状态
    std::atomic<bool> stream_info_received(false);
    StreamInfo stream_info;
    
    // 显示器
    StreamDisplayAsync display;
    g_display = &display;
    
    // 帧重组器
    FrameReassembler reassembler;
    
    // 统计
    std::atomic<uint64_t> received_packets(0);
    std::atomic<uint64_t> received_frames(0);
    std::atomic<uint64_t> received_bytes(0);
    auto start_time = std::chrono::steady_clock::now();
    
    // 设置接收回调
    server.setReceiveCallback([&](std::shared_ptr<Network::Packet> packet) {
        if (g_should_stop || !packet) return;
        
        const auto& data = packet->data;
        
        received_packets++;
        received_bytes += data.size();
        
        if (data.size() < 4) return;
        
        uint32_t magic;
        memcpy(&magic, data.data(), 4);
        
        // 检查是否是流信息包
        if (magic == 0x53545245) {  // "STRE"
            if (data.size() < 20) return;
            
            uint32_t width, height, fps, extradata_size;
            memcpy(&width, data.data() + 4, 4);
            memcpy(&height, data.data() + 8, 4);
            memcpy(&fps, data.data() + 12, 4);
            memcpy(&extradata_size, data.data() + 16, 4);
            
            stream_info.width = static_cast<int>(width);
            stream_info.height = static_cast<int>(height);
            stream_info.fps = static_cast<int>(fps);
            stream_info.codec_id = AV_CODEC_ID_H264;
            
            if (extradata_size > 0 && data.size() >= 20 + extradata_size) {
                stream_info.extradata.assign(
                    data.begin() + 20,
                    data.begin() + 20 + extradata_size
                );
            }
            
            if (!stream_info_received) {
                std::cout << "\n✓ 收到流信息" << std::endl;
                std::cout << "  分辨率: " << stream_info.width << "x" << stream_info.height << std::endl;
                std::cout << "  帧率: " << stream_info.fps << " fps" << std::endl;
                std::cout << "  extradata: " << stream_info.extradata.size() << " 字节" << std::endl;
                stream_info_received = true;
            }
            return;
        }
        
        // 检查是否是帧数据包
        if (magic == 0x4652414D) {  // "FRAM"
            if (data.size() < 25) return;  // header size
            
            uint32_t frame_index;
            int64_t pts;
            uint8_t is_key;
            uint16_t total_frags, frag_idx;
            uint32_t frag_size;
            
            memcpy(&frame_index, data.data() + 4, 4);
            memcpy(&pts, data.data() + 8, 8);
            is_key = data[16];
            memcpy(&total_frags, data.data() + 17, 2);
            memcpy(&frag_idx, data.data() + 19, 2);
            memcpy(&frag_size, data.data() + 21, 4);
            
            if (data.size() < 25 + frag_size) return;
            
            // 添加分片
            bool complete = reassembler.addFragment(
                frame_index, pts, is_key != 0,
                total_frags, frag_idx,
                data.data() + 25, frag_size
            );
            
            if (complete) {
                VideoFrame frame;
                if (reassembler.getCompleteFrame(frame_index, frame)) {
                    frame.width = stream_info.width;
                    frame.height = stream_info.height;
                    
                    if (stream_info_received && display.isRunning()) {
                        display.pushFrame(frame);
                    }
                    
                    received_frames++;
                }
            }
            return;
        }
    });
    
    // 设置信号处理
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
    // ========== 2. 启动接收 ==========
    std::cout << "[2] 启动接收器..." << std::endl;
    std::cout << "等待视频流..." << std::endl;
    std::cout << "按 Ctrl+C 或 Q 键停止" << std::endl << std::endl;
    
    // 异步启动服务器
    if (!server.startAsync()) {
        std::cerr << "无法启动 UDP 服务器" << std::endl;
        return 1;
    }
    
    // 等待流信息
    std::cout << "等待流信息..." << std::endl;
    while (!g_should_stop && !stream_info_received) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    if (g_should_stop) {
        server.stop();
        return 0;
    }
    
    // ========== 3. 初始化显示 ==========
    std::cout << "\n[3] 初始化显示..." << std::endl;
    
    if (!display.initialize(stream_info, "Video Stream (Basic)")) {
        std::cerr << "无法初始化显示" << std::endl;
        server.stop();
        return 1;
    }
    
    display.start();
    
    // ========== 4. 运行显示循环 ==========
    std::cout << "[4] 开始显示..." << std::endl;
    
    // 创建统计和清理线程
    std::thread stats_thread([&]() {
        while (!g_should_stop && display.isRunning()) {
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                now - start_time).count();
            
            if (elapsed > 0) {
                double fps = received_frames / (double)elapsed;
                double kbps = (received_bytes * 8.0 / 1000.0) / elapsed;
                
                std::cout << "\r接收: 包=" << received_packets
                          << ", 帧=" << received_frames
                          << ", 显示=" << display.getDisplayedFrames()
                          << ", 速率=" << std::fixed << std::setprecision(1) << fps << " fps"
                          << ", 带宽=" << kbps << " kbps"
                          << ", 缓冲=" << display.getBufferSize()
                          << "        " << std::flush;
            }
            
            // 清理过期的不完整帧
            reassembler.cleanup(500);
            
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    });
    
    // 运行 SDL 事件循环
    display.runLoop();
    
    g_should_stop = true;
    
    // ========== 5. 停止 ==========
    std::cout << "\n\n[5] 停止..." << std::endl;
    
    display.stop();
    server.stop();
    
    if (stats_thread.joinable()) {
        stats_thread.join();
    }
    
    // ========== 统计 ==========
    auto end_time = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::seconds>(end_time - start_time);
    
    std::cout << "\n========================================" << std::endl;
    std::cout << "接收完成统计:" << std::endl;
    std::cout << "  接收包数: " << received_packets << std::endl;
    std::cout << "  接收帧数: " << received_frames << std::endl;
    std::cout << "  显示帧数: " << display.getDisplayedFrames() << std::endl;
    std::cout << "  接收数据: " << (received_bytes / 1024.0) << " KB" << std::endl;
    std::cout << "  运行时间: " << duration.count() << " 秒" << std::endl;
    if (duration.count() > 0) {
        std::cout << "  平均帧率: " << (received_frames / (double)duration.count()) << " fps" << std::endl;
    }
    std::cout << "========================================" << std::endl;
    
    return 0;
}
