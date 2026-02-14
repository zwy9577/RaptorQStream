/**
 * 视频流发送端 Demo（基础版本，无FEC）
 * 
 * 功能：
 * - 从摄像头/屏幕/URL 采集视频
 * - H.264 编码
 * - UDP 直接发送
 * 
 * 用法：
 *   ./stream_sender_demo <server_addr> <port> [options]
 */

#include <iostream>
#include <string>
#include <csignal>
#include <atomic>
#include <chrono>
#include <iomanip>
#include <cstring>

#include "stream_source.h"
#include "../network/network_client.h"

using namespace AVCodecModule;

std::atomic<bool> g_should_stop(false);

void signalHandler(int sig) {
    std::cout << "\n收到信号 " << sig << "，正在停止..." << std::endl;
    g_should_stop = true;
}

void printUsage(const char* prog) {
    std::cout << "用法: " << prog << " <server_addr> <port> [options]\n"
              << "\n选项:\n"
              << "  -c              使用摄像头（默认）\n"
              << "  -s              使用屏幕采集\n"
              << "  -u <url>        使用 URL 输入\n"
              << "  -w <width>      视频宽度（默认: 640）\n"
              << "  -h <height>     视频高度（默认: 480）\n"
              << "  -f <fps>        帧率（默认: 15）\n"
              << std::endl;
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        printUsage(argv[0]);
        return 1;
    }
    
    std::string server_addr = argv[1];
    uint16_t port = static_cast<uint16_t>(std::stoi(argv[2]));
    
    // 默认参数（低分辨率低帧率，适合基础 UDP 传输）
    enum class SourceMode { CAMERA, SCREEN, URL } mode = SourceMode::CAMERA;
    std::string url;
    int width = 640;
    int height = 480;
    int fps = 15;
    
    // 解析参数
    for (int i = 3; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "-c") {
            mode = SourceMode::CAMERA;
        } else if (arg == "-s") {
            mode = SourceMode::SCREEN;
        } else if (arg == "-u" && i + 1 < argc) {
            mode = SourceMode::URL;
            url = argv[++i];
        } else if (arg == "-w" && i + 1 < argc) {
            width = std::stoi(argv[++i]);
        } else if (arg == "-h" && i + 1 < argc) {
            height = std::stoi(argv[++i]);
        } else if (arg == "-f" && i + 1 < argc) {
            fps = std::stoi(argv[++i]);
        }
    }
    
    std::cout << "========================================" << std::endl;
    std::cout << "   视频流发送端 Demo (基础版本)" << std::endl;
    std::cout << "   StreamSource -> UDP" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "目标地址: " << server_addr << ":" << port << std::endl;
    std::cout << "视频源: ";
    switch (mode) {
        case SourceMode::CAMERA: std::cout << "摄像头" << std::endl; break;
        case SourceMode::SCREEN: std::cout << "屏幕采集" << std::endl; break;
        case SourceMode::URL: std::cout << "URL: " << url << std::endl; break;
    }
    std::cout << "分辨率: " << width << "x" << height << " @ " << fps << " fps" << std::endl;
    std::cout << "========================================" << std::endl << std::endl;
    
    // ========== 1. 初始化视频源 ==========
    std::cout << "[1] 初始化视频源..." << std::endl;
    StreamSource source;
    
    bool opened = false;
    switch (mode) {
        case SourceMode::CAMERA:
            opened = source.openCamera(0, width, height, fps);
            break;
        case SourceMode::SCREEN:
            opened = source.openScreen("0", fps);
            break;
        case SourceMode::URL:
            opened = source.openURL(url);
            break;
    }
    
    if (!opened) {
        std::cerr << "无法打开视频源" << std::endl;
        return 1;
    }
    
    const StreamInfo& info = source.getStreamInfo();
    std::cout << "视频源已打开: " << info.width << "x" << info.height 
              << " @ " << info.fps << " fps" << std::endl << std::endl;
    
    // ========== 2. 初始化 UDP 客户端 ==========
    std::cout << "[2] 初始化 UDP 发送..." << std::endl;
    Network::UDPClient client;
    client.setDefaultTarget(server_addr, port);
    
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
    std::cout << "UDP 客户端已初始化，目标: " << server_addr << ":" << port << std::endl << std::endl;
    
    // ========== 3. 发送流信息 ==========
    std::cout << "[3] 发送流信息..." << std::endl;
    
    // 格式: [magic(4)] [width(4)] [height(4)] [fps(4)] [extradata_size(4)] [extradata...]
    std::vector<uint8_t> info_data;
    uint32_t magic = 0x53545245;  // "STRE"
    info_data.insert(info_data.end(), 
        reinterpret_cast<uint8_t*>(&magic), 
        reinterpret_cast<uint8_t*>(&magic) + 4);
    
    uint32_t w = info.width, h = info.height, f = info.fps;
    info_data.insert(info_data.end(), 
        reinterpret_cast<uint8_t*>(&w), 
        reinterpret_cast<uint8_t*>(&w) + 4);
    info_data.insert(info_data.end(), 
        reinterpret_cast<uint8_t*>(&h), 
        reinterpret_cast<uint8_t*>(&h) + 4);
    info_data.insert(info_data.end(), 
        reinterpret_cast<uint8_t*>(&f), 
        reinterpret_cast<uint8_t*>(&f) + 4);
    
    uint32_t extradata_size = static_cast<uint32_t>(info.extradata.size());
    info_data.insert(info_data.end(), 
        reinterpret_cast<uint8_t*>(&extradata_size), 
        reinterpret_cast<uint8_t*>(&extradata_size) + 4);
    
    if (!info.extradata.empty()) {
        info_data.insert(info_data.end(), info.extradata.begin(), info.extradata.end());
    }
    
    // 发送多次确保接收
    for (int i = 0; i < 5; i++) {
        client.send(info_data);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    std::cout << "流信息已发送 (" << info_data.size() << " 字节, extradata=" 
              << info.extradata.size() << " 字节)" << std::endl << std::endl;
    
    // ========== 4. 开始采集并发送 ==========
    std::cout << "[4] 开始采集并发送..." << std::endl;
    std::cout << "按 Ctrl+C 停止" << std::endl << std::endl;
    
    auto start_time = std::chrono::steady_clock::now();
    std::atomic<uint64_t> sent_frames(0);
    std::atomic<uint64_t> sent_bytes(0);
    std::atomic<uint64_t> failed_frames(0);
    
    // 最大 UDP 包大小
    const size_t kMaxUdpSize = 1400;
    
    // 设置帧回调
    source.setFrameCallback([&](const VideoFrame& frame) {
        if (g_should_stop) return;
        
        // 创建帧头
        // 格式: [magic(4)] [index(4)] [pts(8)] [is_key(1)] [total_fragments(2)] [fragment_idx(2)] [data_size(4)] [data...]
        
        // 如果数据太大，需要分片
        size_t header_size = 4 + 4 + 8 + 1 + 2 + 2 + 4;
        size_t max_payload = kMaxUdpSize - header_size;
        size_t total_fragments = (frame.data.size() + max_payload - 1) / max_payload;
        
        for (size_t frag_idx = 0; frag_idx < total_fragments; frag_idx++) {
            size_t offset = frag_idx * max_payload;
            size_t frag_size = std::min(max_payload, frame.data.size() - offset);
            
            std::vector<uint8_t> pkt_data;
            pkt_data.reserve(header_size + frag_size);
            
            uint32_t frame_magic = 0x4652414D;  // "FRAM"
            pkt_data.insert(pkt_data.end(),
                reinterpret_cast<const uint8_t*>(&frame_magic),
                reinterpret_cast<const uint8_t*>(&frame_magic) + 4);
            
            pkt_data.insert(pkt_data.end(),
                reinterpret_cast<const uint8_t*>(&frame.index),
                reinterpret_cast<const uint8_t*>(&frame.index) + 4);
            
            pkt_data.insert(pkt_data.end(),
                reinterpret_cast<const uint8_t*>(&frame.pts),
                reinterpret_cast<const uint8_t*>(&frame.pts) + 8);
            
            uint8_t is_key = frame.is_key_frame ? 1 : 0;
            pkt_data.push_back(is_key);
            
            uint16_t total_frags = static_cast<uint16_t>(total_fragments);
            uint16_t frag_index = static_cast<uint16_t>(frag_idx);
            pkt_data.insert(pkt_data.end(),
                reinterpret_cast<const uint8_t*>(&total_frags),
                reinterpret_cast<const uint8_t*>(&total_frags) + 2);
            pkt_data.insert(pkt_data.end(),
                reinterpret_cast<const uint8_t*>(&frag_index),
                reinterpret_cast<const uint8_t*>(&frag_index) + 2);
            
            uint32_t data_size = static_cast<uint32_t>(frag_size);
            pkt_data.insert(pkt_data.end(),
                reinterpret_cast<const uint8_t*>(&data_size),
                reinterpret_cast<const uint8_t*>(&data_size) + 4);
            
            pkt_data.insert(pkt_data.end(), 
                frame.data.begin() + offset, 
                frame.data.begin() + offset + frag_size);
            
            // 发送
            if (client.send(pkt_data) > 0) {
                sent_bytes += pkt_data.size();
            } else {
                failed_frames++;
            }
        }
        
        sent_frames++;
        
        if (sent_frames % 15 == 0) {
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                now - start_time).count();
            double fps_actual = elapsed > 0 ? sent_frames / (double)elapsed : 0;
            double kbps = elapsed > 0 ? (sent_bytes * 8.0 / 1000.0) / elapsed : 0;
            
            std::cout << "\r发送: 帧=" << sent_frames 
                      << ", 速率=" << std::fixed << std::setprecision(1) << fps_actual << " fps"
                      << ", 带宽=" << kbps << " kbps"
                      << ", 失败=" << failed_frames
                      << "        " << std::flush;
        }
    });
    
    // 启动采集
    source.start();
    
    // 等待退出
    while (!g_should_stop && source.isRunning()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    // ========== 5. 停止 ==========
    std::cout << "\n\n[5] 停止采集..." << std::endl;
    source.stop();
    
    // ========== 统计 ==========
    auto end_time = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::seconds>(end_time - start_time);
    
    std::cout << "\n========================================" << std::endl;
    std::cout << "发送完成统计:" << std::endl;
    std::cout << "  发送帧数: " << sent_frames << std::endl;
    std::cout << "  发送数据: " << (sent_bytes / 1024.0) << " KB" << std::endl;
    std::cout << "  失败帧数: " << failed_frames << std::endl;
    std::cout << "  运行时间: " << duration.count() << " 秒" << std::endl;
    if (duration.count() > 0) {
        std::cout << "  平均帧率: " << (sent_frames / (double)duration.count()) << " fps" << std::endl;
    }
    std::cout << "========================================" << std::endl;
    
    return 0;
}
