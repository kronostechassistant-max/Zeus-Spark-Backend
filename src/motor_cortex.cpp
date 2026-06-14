#include "motor_cortex.h"
#include <iostream>
#include <chrono>
#include <boost/asio.hpp>

using websocketpp::lib::placeholders::_1;
using websocketpp::lib::placeholders::_2;
using websocketpp::lib::bind;
using boost::asio::ip::udp;

MotorCortex::MotorCortex(const std::string& ip, int port) 
    : ip_(ip), port_(port), ws_url_("ws://" + ip + ":" + std::to_string(port)), 
      running_(false), connected_(false), force_update_(false) {
    
    state_ = {
        {"N", false}, {"O", false}, {"P", false}, {"M", false}, {"J", false},
        {"E", false}, {"F", false}, {"G", false}, {"I", ""}, {"K", {0, 0}}
    };

    client_.clear_access_channels(websocketpp::log::alevel::all);
    client_.clear_error_channels(websocketpp::log::elevel::all);
    client_.init_asio();
    
    client_.set_open_handler(bind(&MotorCortex::on_open, this, _1));
    client_.set_close_handler(bind(&MotorCortex::on_close, this, _1));
    client_.set_fail_handler(bind(&MotorCortex::on_fail, this, _1));
}

MotorCortex::~MotorCortex() {
    stop();
}

void MotorCortex::start() {
    running_ = true;
    ws_thread_ = std::thread(&MotorCortex::ws_thread_func, this);
    udp_thread_ = std::thread(&MotorCortex::udp_listen_thread, this);
    std::cout << "[ZEUS MOTOR] Motor Cortex Relay Active (UDP:5005)." << std::endl;
}

void MotorCortex::stop() {
    running_ = false;
    trigger_stop();
    if (connected_) {
        websocketpp::lib::error_code ec;
        client_.close(hdl_, websocketpp::close::status::normal, "", ec);
    }
    client_.stop();
    if (ws_thread_.joinable()) ws_thread_.join();
    if (udp_thread_.joinable()) udp_thread_.join();
}

void MotorCortex::send_action(const std::string& action) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    state_["I"] = action;
    if (action == "forward") state_["K"] = {0, 100};
    else if (action == "backward") state_["K"] = {0, -100};
    else if (action == "move left") state_["K"] = {-100, 0};
    else if (action == "move right") state_["K"] = {100, 0};
    else if (action == "turn left") state_["K"] = {0, 0};
    else if (action == "turn right") state_["K"] = {0, 0};
    else state_["K"] = {0, 0};
    force_update_ = true;
}

void MotorCortex::set_joystick(int x, int y) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    state_["I"] = "";
    state_["K"] = {x, y};
    force_update_ = true;
}

void MotorCortex::trigger_stop() {
    std::lock_guard<std::mutex> lock(state_mutex_);
    state_["I"] = "stop";
    state_["K"] = {0, 0};
    state_["F"] = true;
    force_update_ = true;
}

std::string MotorCortex::construct_payload() {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return state_.dump();
}

void MotorCortex::on_open(websocketpp::connection_hdl hdl) {
    std::cout << "[ZEUS MOTOR] High-Speed Link Established. ⚡" << std::endl;
    hdl_ = hdl;
    connected_ = true;

    websocketpp::lib::error_code ec;
    ws_client::connection_ptr con = client_.get_con_from_hdl(hdl, ec);
    if (!ec) {
        boost::asio::ip::tcp::no_delay option(true);
        boost::system::error_code bec;
        con->get_socket().set_option(option, bec);
        if (!bec) {
            std::cout << "[ZEUS MOTOR] Real-Time Socket Mode Enabled (TCP_NODELAY)." << std::endl;
        }
    }

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        state_["G"] = true; // Pulse Reset ON
    }
    force_update_ = true;
}

void MotorCortex::on_close(websocketpp::connection_hdl hdl) { connected_ = false; }
void MotorCortex::on_fail(websocketpp::connection_hdl hdl) { connected_ = false; }

void MotorCortex::udp_listen_thread() {
    try {
        boost::asio::io_context io_context;
        udp::socket socket(io_context, udp::endpoint(udp::v4(), 5005));
        
        boost::asio::socket_base::receive_buffer_size option(65536);
        socket.set_option(option);

        while (running_) {
            char data[1024];
            udp::endpoint remote_endpoint;
            boost::system::error_code error;
            size_t length = socket.receive_from(boost::asio::buffer(data), remote_endpoint, 0, error);
            if (error && error != boost::asio::error::message_size) break;
            
            std::string cmd(data, length);
            if (cmd == "forward") send_action("forward");
            else if (cmd == "backward") send_action("backward");
            else if (cmd == "move left") send_action("move left");
            else if (cmd == "move right") send_action("move right");
            else if (cmd == "turn left") send_action("turn left");
            else if (cmd == "turn right") send_action("turn right");
            else if (cmd == "stop") trigger_stop();
            else if (cmd.find("joy:") == 0) {
                size_t comma = cmd.find(",");
                int x = std::stoi(cmd.substr(4, comma - 4));
                int y = std::stoi(cmd.substr(comma + 1));
                set_joystick(x, y);
            }
        }
    } catch (std::exception& e) {
        std::cerr << "[ZEUS MOTOR] UDP Bridge Error: " << e.what() << std::endl;
    }
}

void MotorCortex::ws_thread_func() {
    std::string last_payload = "";
    int ticks_since_send = 0;

    std::thread asio_thread([this]() {
        while(running_) {
            try {
                websocketpp::lib::error_code ec;
                ws_client::connection_ptr con = client_.get_connection(ws_url_, ec);
                if (ec) {
                    std::this_thread::sleep_for(std::chrono::seconds(1));
                    continue;
                }
                client_.connect(con);
                client_.run();
                client_.reset();
            } catch(...) {}
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    });

    while (running_) {
        if (connected_) {
            std::string current_payload = construct_payload();
            bool should_send = false;
            {
                std::lock_guard<std::mutex> lock(state_mutex_);
                // Delta-Transmission: Only send changes or 1Hz keepalive
                if (current_payload != last_payload || force_update_ || ticks_since_send >= 10) {
                    should_send = true;
                    force_update_ = false;
                }
            }

            if (should_send) {
                websocketpp::lib::error_code ec;
                client_.send(hdl_, current_payload, websocketpp::frame::opcode::text, ec);
                last_payload = current_payload;
                ticks_since_send = 0;

                // POST-SEND CLEANUP: Ensure pulse flags are reset
                {
                    std::lock_guard<std::mutex> lock(state_mutex_);
                    if (state_["G"] == true) state_["G"] = false;
                    if (state_["F"] == true) state_["F"] = false;
                }
            } else {
                ticks_since_send++;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(66)); // 15Hz Heartbeat
    }
    if (asio_thread.joinable()) asio_thread.join();
}
