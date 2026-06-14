#pragma once
#include <string>
#include <thread>
#include <atomic>
#include <mutex>
#include <opencv2/opencv.hpp>

class VisionNerve {
public:
    VisionNerve(const std::string& ip, int port);
    ~VisionNerve();

    void start();
    void stop();
    cv::Mat get_latest_frame();
    bool is_connected() const;
    int get_fps() const;

private:
    void capture_loop();

    std::string stream_url_;
    std::atomic<bool> running_;
    std::atomic<bool> connected_;
    std::atomic<int> current_fps_;
    
    std::thread capture_thread_;
    std::mutex frame_mutex_;
    cv::Mat latest_frame_;
};
