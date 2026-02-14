/**
 * 视频流发送端 Demo（带 RaptorQ FEC）
 * 
 * 功能：
 * - 从摄像头/屏幕/URL 采集视频
 * - H.264 编码
 * - RaptorQ FEC 编码
 * - UDP 发送
 * 
 * 用法：
 *   ./stream_sender_demo <server_addr> <port> [options]
 * 
 * 选项：
 *   -c              使用摄像头（默认）
 *   -s              使用屏幕采集
 *   -u <url>        使用 URL 输入
 *   -w <width>      视频宽度（默认: 1280）
 *   -h <height>     视频高度（默认: 720）
 *   -f <fps>        帧率（默认: 30）
 *   -r <ratio>      FEC 修复比例（默认: 0.2）
 */

#include <iostream>
#include <string>
#include <csignal>
#include <atomic>
#include <chrono>
#include <iomanip>

#include "av_codec/stream_source.h"
#include "send_center.h"

using namespace AVCodecModule;

// 全局控制
std::atomic<bool> g_should_stop(false);

void signalHandler(int sig) {
    std::cout << "\n收到信号 " << sig << "，正在停止..." << std::endl;
    g_should_stop = true;
    // 不在信号处理中调用 stop()，让主循环处理
}

void printUsage(const char* prog) {
    std::cout << "用法: " << prog << " <server_addr> <port> [options]\n"
              << "\n选项:\n"
              << "  -c              使用摄像头（默认）\n"
              << "  -s              使用屏幕采集\n"
              << "  -u <url>        使用 URL 输入（RTSP/RTMP/文件）\n"
              << "  -w <width>      视频宽度（默认: 1280）\n"
              << "  -h <height>     视频高度（默认: 720）\n"
              << "  -f <fps>        帧率（默认: 30）\n"
              << "  -r <ratio>      FEC 修复比例（默认: 0.2）\n"
              << "  -b <bitrate>    比特率 kbps（默认: 2000）\n"
              << std::endl;
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        printUsage(argv[0]);
        return 1;
    }
    
    std::string server_addr = argv[1];
    uint16_t port = static_cast<uint16_t>(std::stoi(argv[2]));
    
    // 默认参数
    enum class SourceMode { CAMERA, SCREEN, URL } mode = SourceMode::CAMERA;
    std::string url;
    int width = 1280;
    int height = 720;
    int fps = 30;
    float repair_ratio = 0.2f;
    int bitrate = 2000;  // kbps
    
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
        } else if (arg == "-r" && i + 1 < argc) {
            repair_ratio = std::stof(argv[++i]);
        } else if (arg == "-b" && i + 1 < argc) {
            bitrate = std::stoi(argv[++i]);
        }
    }
    
    std::cout << "========================================" << std::endl;
    std::cout << "   视频流发送端 Demo (RaptorQ FEC)" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "目标地址: " << server_addr << ":" << port << std::endl;
    std::cout << "视频源: ";
    switch (mode) {
        case SourceMode::CAMERA: std::cout << "摄像头" << std::endl; break;
        case SourceMode::SCREEN: std::cout << "屏幕采集" << std::endl; break;
        case SourceMode::URL: std::cout << "URL: " << url << std::endl; break;
    }
    std::cout << "分辨率: " << width << "x" << height << " @ " << fps << " fps" << std::endl;
    std::cout << "比特率: " << bitrate << " kbps" << std::endl;
    std::cout << "FEC 修复比例: " << (repair_ratio * 100) << "%" << std::endl;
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
    
    // ========== 2. 初始化 RaptorQ 发送器 ==========
    std::cout << "[2] 初始化 RaptorQ 发送器..." << std::endl;
    SendCenter send_center(server_addr, port, 1024, 4);
    send_center.setRepairRatio(repair_ratio);
    
    // 设置信号处理
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
    send_center.start();
    std::cout << "发送器已启动" << std::endl << std::endl;
    
    // ========== 3. 发送流信息（extradata） ==========
    std::cout << "[3] 发送流信息..." << std::endl;
    
    // 创建包含 StreamInfo 的数据包
    std::vector<uint8_t> info_data;
    // 格式: [magic(4)] [width(4)] [height(4)] [fps(4)] [extradata_size(4)] [extradata...]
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
    
    auto info_str = std::make_shared<std::string>(
        reinterpret_cast<char*>(info_data.data()), info_data.size());
    send_center.sendData(info_str);
    std::cout << "流信息已发送 (" << info_data.size() << " 字节)" << std::endl << std::endl;
    
    // ========== 4. 开始采集并发送 ==========
    std::cout << "[4] 开始采集并发送..." << std::endl;
    std::cout << "按 Ctrl+C 停止" << std::endl << std::endl;
    
    auto start_time = std::chrono::steady_clock::now();
    std::atomic<uint64_t> sent_frames(0);
    std::atomic<uint64_t> sent_bytes(0);
    
    // 设置帧回调
    source.setFrameCallback([&](const VideoFrame& frame) {
        if (g_should_stop) return;
        
        // 创建帧数据包
        // 格式: [magic(4)] [index(4)] [pts(8)] [is_key(1)] [data_size(4)] [data...]
        std::vector<uint8_t> pkt_data;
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
        
        uint32_t data_size = static_cast<uint32_t>(frame.data.size());
        pkt_data.insert(pkt_data.end(),
            reinterpret_cast<const uint8_t*>(&data_size),
            reinterpret_cast<const uint8_t*>(&data_size) + 4);
        
        pkt_data.insert(pkt_data.end(), frame.data.begin(), frame.data.end());
        
        // 通过 RaptorQ 发送
        auto pkt_str = std::make_shared<std::string>(
            reinterpret_cast<char*>(pkt_data.data()), pkt_data.size());
        
        if (send_center.sendData(pkt_str)) {
            sent_frames++;
            sent_bytes += pkt_data.size();
            
            if (sent_frames % 30 == 0) {
                auto now = std::chrono::steady_clock::now();
                auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                    now - start_time).count();
                double fps_actual = elapsed > 0 ? sent_frames / (double)elapsed : 0;
                double mbps = elapsed > 0 ? (sent_bytes * 8.0 / 1000000.0) / elapsed : 0;
                
                std::cout << "\r发送: 帧=" << sent_frames 
                          << ", 速率=" << std::fixed << std::setprecision(1) << fps_actual << " fps"
                          << ", 带宽=" << mbps << " Mbps"
                          << ", 队列=" << send_center.getQueueSize()
                          << "        " << std::flush;
            }
        }
        
        // 控制发送速度
        while (!g_should_stop && send_center.getQueueSize() > 30) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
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
    source.close();
    
    // 等待队列清空（最多等 3 秒）
    std::cout << "等待发送完成..." << std::endl;
    int wait_count = 0;
    while (send_center.getQueueSize() > 0 && wait_count < 30) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        wait_count++;
    }
    
    if (send_center.getQueueSize() > 0) {
        std::cout << "队列仍有 " << send_center.getQueueSize() << " 个待发送，强制停止" << std::endl;
    }
    
    std::cout << "停止发送器..." << std::endl;
    send_center.stop();
    
    // ========== 统计 ==========
    auto end_time = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::seconds>(end_time - start_time);
    
    std::cout << "\n========================================" << std::endl;
    std::cout << "发送完成统计:" << std::endl;
    std::cout << "  发送帧数: " << sent_frames << std::endl;
    std::cout << "  发送数据: " << (sent_bytes / 1024.0 / 1024.0) << " MB" << std::endl;
    std::cout << "  运行时间: " << duration.count() << " 秒" << std::endl;
    if (duration.count() > 0) {
        std::cout << "  平均帧率: " << (sent_frames / (double)duration.count()) << " fps" << std::endl;
        std::cout << "  平均带宽: " << (sent_bytes * 8.0 / 1000000.0 / duration.count()) << " Mbps" << std::endl;
    }
    std::cout << "========================================" << std::endl;
    
    return 0;
}
