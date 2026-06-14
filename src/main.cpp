#include <iostream>
#include "motor_cortex.h"
#include <chrono>
#include <csignal>
#include <thread>

std::atomic<bool> g_running(true);
void signalHandler(int signum) { 
    std::cout << "[SYSTEM] Relay Shutdown Signal Received." << std::endl;
    g_running = false; 
}

int main() {
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

    std::cout << "=======================================" << std::endl;
    std::cout << "   ZEUS' SPARK: NATIVE MOTOR RELAY     " << std::endl;
    std::cout << "=======================================" << std::endl;

    // Headless Backend: Focused purely on Motor Heartbeat & UDP Bridge
    MotorCortex muscles("192.168.4.1", 8765);
    muscles.start();

    std::cout << "[SYSTEM] Relay Active. Listening for local commands on UDP:5005..." << std::endl;
    
    // Main loop: Headless wait
    while (g_running) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    muscles.stop();
    std::cout << "[SYSTEM] Relay Shutdown Complete." << std::endl;
    return 0;
}
