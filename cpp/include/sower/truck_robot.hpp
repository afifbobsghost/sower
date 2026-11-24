#pragma once
#include <string>
#include "sower/camera.hpp"
#include "sower/robot.hpp"
#include "sower/serial_port.hpp"
#include "sower/settings.hpp"

class TruckRobot : public Robot {
public:
    TruckRobot(const Settings& settings, SerialPort& port, Camera& camera);
    bool next_spot() override;
    cv::Mat look() override;
    void drop() override;
    void stop() override;

private:
    std::string ask(const std::string& command, int timeoutMs);
    SerialPort& port;
    Camera& camera;
    Settings s;
};
