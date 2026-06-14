#pragma once
#include <string>
#include <nlohmann/json.hpp>
#include <atomic>
#include <thread>
#include <mutex>
#include <websocketpp/config/asio_no_tls_client.hpp>
#include <websocketpp/client.hpp>

typedef websocketpp::client<websocketpp::config::asio_client> ws_client;

class MotorCortex {
public:
    MotorCortex(const std::string& ip, int port);
    ~MotorCortex();

    void start();
    void stop();
    
    // Core Movement API
    void send_action(const std::string& action);
    void set_joystick(int x, int y);
    void trigger_stop();
    
    bool is_connected() const;

private:
    void ws_thread_func();
    void udp_listen_thread();
    std::string construct_payload();

    std::string ip_;
    int port_;
    std::string ws_url_;
    std::atomic<bool> running_;
    std::atomic<bool> connected_;
    
    std::thread ws_thread_;
    std::thread udp_thread_;
    std::mutex state_mutex_;
    
    // Hardware State
    nlohmann::json state_;
    bool force_update_;
    
    // WebSocket
    ws_client client_;
    websocketpp::connection_hdl hdl_;
    
    void on_open(websocketpp::connection_hdl hdl);
    void on_close(websocketpp::connection_hdl hdl);
    void on_fail(websocketpp::connection_hdl hdl);
};
