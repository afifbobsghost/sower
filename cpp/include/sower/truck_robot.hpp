/* Real truck from Pi side, sends text command and waits for answer */
#pragma once
#include <string>
#include "sower/camera.hpp"
#include "sower/robot.hpp"
#include "sower/serial_port.hpp"
#include "sower/settings.hpp"


class TruckRobot : public Robot {
private:
    std::string ask(const std::string& command, int timeoutMs); //send line, wait for answer
    SerialPort& port;
    Camera& camera;
    Settings s;

public:
    TruckRobot(const Settings& settings, SerialPort& port, Camera& camera);
    bool next_spot() override; //NEXT, ARRIVED n or END, throws on ABORT
    cv::Mat look() override; //camera picture
    void drop() override; //DROP, DROPPED
    void stop() override; //STOP
};
