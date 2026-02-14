/**
 * 视频流接收端 Demo（带 RaptorQ FEC）
 * 
 * 功能：
 * - UDP 接收
 * - RaptorQ FEC 解码
 * - H.264 解码
 * - SDL2 实时显示
 * 
 * 用法：
 *   ./stream_receiver_demo <port> [options]
 * 
 * 选项：
 *   -t <threads>    解码线程数（默认: 4）
 *   -v              详细模式
 */

#include <iostream>
#include <string>
#include <csignal>
#include <atomic>
#include <chrono>
#include <cstring>
#include <iomanip>

#include "av_codec/stream_display.h"
#include "receiver_center.h"

using namespace AVCodecModule;

// 全局控制
std::atomic<bool> g_should_stop(false);
ReceiverCenter* g_receiver_center = nullptr;
StreamDisplayAsync* g_display = nullptr;

void signalHandler(int sig) {
    std::cout << "\n收到信号 " << sig << "，正在停止..." << std::endl;
    g_should_stop = true;
    if (g_display) {
        g_display->stop();
    }
    if (g_receiver_center) {
        g_receiver_center->stop();
    }
}

void printUsage(const char* prog) {
    std::cout << "用法: " << prog << " <port> [options]\n"
              << "\n选项:\n"
              << "  -t <threads>    解码线程数（默认: 4）\n"
              << "  -v              详细模式\n"
              << std::endl;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }
    
    uint16_t port = static_cast<uint16_t>(std::stoi(argv[1]));
    int thread_count = 4;
    bool verbose = false;
    
    // 解析参数
    for (int i = 2; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "-t" && i + 1 < argc) {
            thread_count = std::stoi(argv[++i]);
        } else if (arg == "-v") {
            verbose = true;
        }
    }
    
    std::cout << "========================================" << std::endl;
    std::cout << "   视频流接收端 Demo (RaptorQ FEC)" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "监听端口: " << port << std::endl;
    std::cout << "解码线程: " << thread_count << std::endl;
    std::cout << "========================================" << std::endl << std::endl;
    
    // ========== 1. 初始化接收器 ==========
    std::cout << "[1] 初始化 RaptorQ 接收器..." << std::endl;
    ReceiverCenter receiver_center(port, thread_count);
    g_receiver_center = &receiver_center;
    
    // 流信息
    std::atomic<bool> stream_info_received(false);
    StreamInfo stream_info;
    
    // 显示器
    StreamDisplayAsync display;
    g_display = &display;
    
    // 统计
    std::atomic<uint64_t> received_frames(0);
    std::atomic<uint64_t> received_bytes(0);
    auto start_time = std::chrono::steady_clock::now();
    
    // 设置数据回调
    receiver_center.setMsgCallback(
        [&](const std::vector<uint8_t>& data) {
            if (g_should_stop) return;
            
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
                
                std::cout << "\n✓ 收到流信息" << std::endl;
                std::cout << "  分辨率: " << stream_info.width << "x" << stream_info.height << std::endl;
                std::cout << "  帧率: " << stream_info.fps << " fps" << std::endl;
                std::cout << "  extradata: " << stream_info.extradata.size() << " 字节";
                if (!stream_info.extradata.empty()) {
                    std::cout << " (前4字节: ";
                    for (size_t i = 0; i < std::min(stream_info.extradata.size(), size_t(4)); i++) {
                        printf("%02x ", stream_info.extradata[i]);
                    }
                    std::cout << ")";
                }
                std::cout << std::endl;
                
                stream_info_received = true;
                return;
            }
            
            // 检查是否是帧数据包
            if (magic == 0x4652414D) {  // "FRAM"
                if (data.size() < 21) return;
                
                VideoFrame frame;
                memcpy(&frame.index, data.data() + 4, 4);
                memcpy(&frame.pts, data.data() + 8, 8);
                frame.is_key_frame = data[16] != 0;
                
                uint32_t data_size;
                memcpy(&data_size, data.data() + 17, 4);
                
                if (data.size() >= 21 + data_size) {
                    frame.data.assign(
                        data.begin() + 21,
                        data.begin() + 21 + data_size
                    );
                    frame.dts = frame.pts;
                    frame.width = stream_info.width;
                    frame.height = stream_info.height;
                    
                    // 推送到显示队列
                    if (stream_info_received && display.isRunning()) {
                        display.pushFrame(frame);
                    }
                    
                    received_frames++;
                    
                    if (verbose && frame.is_key_frame) {
                        std::cout << "\n关键帧 #" << frame.index 
                                  << " (大小: " << frame.data.size() << " 字节)" << std::endl;
                    }
                }
                return;
            }
            
            if (verbose) {
                std::cout << "未知数据包: magic=0x" << std::hex << magic 
                          << std::dec << ", 大小=" << data.size() << std::endl;
            }
        }
    );
    
    // 设置信号处理
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
    // ========== 2. 启动接收 ==========
    std::cout << "[2] 启动接收器..." << std::endl;
    std::cout << "等待视频流..." << std::endl;
    std::cout << "按 Ctrl+C 或 Q 键停止" << std::endl << std::endl;
    
    // 在后台线程中启动接收
    std::thread receiver_thread([&]() {
        receiver_center.start();
    });
    
    // 等待流信息
    std::cout << "等待流信息..." << std::endl;
    while (!g_should_stop && !stream_info_received) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    if (g_should_stop) {
        receiver_center.stop();
        if (receiver_thread.joinable()) {
            receiver_thread.detach();
        }
        return 0;
    }
    
    // ========== 3. 初始化显示 ==========
    std::cout << "\n[3] 初始化显示..." << std::endl;
    
    if (!display.initialize(stream_info, "Video Stream Receiver")) {
        std::cerr << "无法初始化显示" << std::endl;
        receiver_center.stop();
        if (receiver_thread.joinable()) {
            receiver_thread.detach();
        }
        return 1;
    }
    
    // 启动显示
    display.start();
    
    // ========== 4. 运行显示循环 ==========
    std::cout << "[4] 开始显示..." << std::endl;
    
    // 创建统计输出线程
    std::thread stats_thread([&]() {
        while (!g_should_stop && display.isRunning()) {
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                now - start_time).count();
            
            if (elapsed > 0) {
                double fps = received_frames / (double)elapsed;
                double mbps = (received_bytes * 8.0 / 1000000.0) / elapsed;
                
                std::cout << "\r接收: 帧=" << received_frames
                          << ", 显示=" << display.getDisplayedFrames()
                          << ", 速率=" << std::fixed << std::setprecision(1) << fps << " fps"
                          << ", 带宽=" << mbps << " Mbps"
                          << ", 缓冲=" << display.getBufferSize()
                          << "        " << std::flush;
            }
            
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    });
    
    // 运行 SDL 事件循环（阻塞，直到窗口关闭或 Ctrl+C）
    display.runLoop();
    
    g_should_stop = true;
    
    // ========== 5. 停止 ==========
    std::cout << "\n\n[5] 停止..." << std::endl;
    
    display.stop();
    receiver_center.stop();
    
    if (stats_thread.joinable()) {
        stats_thread.join();
    }
    
    if (receiver_thread.joinable()) {
        receiver_thread.detach();
    }
    
    // ========== 统计 ==========
    auto end_time = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::seconds>(end_time - start_time);
    
    std::cout << "\n========================================" << std::endl;
    std::cout << "接收完成统计:" << std::endl;
    std::cout << "  接收帧数: " << received_frames << std::endl;
    std::cout << "  显示帧数: " << display.getDisplayedFrames() << std::endl;
    std::cout << "  接收数据: " << (received_bytes / 1024.0 / 1024.0) << " MB" << std::endl;
    std::cout << "  运行时间: " << duration.count() << " 秒" << std::endl;
    if (duration.count() > 0) {
        std::cout << "  平均帧率: " << (received_frames / (double)duration.count()) << " fps" << std::endl;
    }
    std::cout << "========================================" << std::endl;
    
    return 0;
}
