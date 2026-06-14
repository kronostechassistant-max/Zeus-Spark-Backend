#include "vision_nerve.h"
#include <iostream>
#include <chrono>
#include <boost/asio.hpp>

using boost::asio::ip::tcp;

VisionNerve::VisionNerve(const std::string& ip, int port) 
    : stream_url_("http://" + ip + ":" + std::to_string(port) + "/mjpg"),
      running_(false), connected_(false), current_fps_(0) {}

VisionNerve::~VisionNerve() {
    stop();
}

void VisionNerve::start() {
    running_ = true;
    capture_thread_ = std::thread(&VisionNerve::capture_loop, this);
    std::cout << "[ZEUS OPTIC] Vision Nerve initialized (Industry Standard C++)." << std::endl;
}

void VisionNerve::stop() {
    running_ = false;
    if (capture_thread_.joinable()) {
        capture_thread_.join();
    }
}

cv::Mat VisionNerve::get_latest_frame() {
    std::lock_guard<std::mutex> lock(frame_mutex_);
    return latest_frame_.clone();
}

bool VisionNerve::is_connected() const { return connected_; }
int VisionNerve::get_fps() const { return current_fps_; }

void VisionNerve::capture_loop() {
    while (running_) {
        try {
            // Use OpenCV with FFMPEG backend for maximum ARM acceleration
            cv::VideoCapture cap(stream_url_, cv::CAP_FFMPEG);
            
            // Hard-coded hardware optimizations
            cap.set(cv::CAP_PROP_BUFFERSIZE, 1); // DROP QUEUED FRAMES
            cap.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M','J','P','G'));

            if (!cap.isOpened()) {
                connected_ = false;
                std::this_thread::sleep_for(std::chrono::seconds(1));
                continue;
            }

            connected_ = true;
            auto last_time = std::chrono::steady_clock::now();
            int frames = 0;

            while (running_) {
                cv::Mat frame;
                if (!cap.read(frame)) {
                    break; // Link severed, reconnect
                }

                {
                    std::lock_guard<std::mutex> lock(frame_mutex_);
                    latest_frame_ = frame;
                }

                frames++;
                auto now = std::chrono::steady_clock::now();
                if (std::chrono::duration_cast<std::chrono::seconds>(now - last_time).count() >= 1) {
                    current_fps_ = frames;
                    frames = 0;
                    last_time = now;
                }
            }
            cap.release();
        } catch (...) {
            connected_ = false;
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }
}
