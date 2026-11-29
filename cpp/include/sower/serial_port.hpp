/* USB serial to the ESP32, one line of text at a time (Linux only) */
#pragma once
#include <string>


class SerialPort {
private:
    int fd;
    std::string buffer; //received, not used yet

public:
    SerialPort(const std::string& device, int baud = 115200);
    ~SerialPort();
    void send_line(const std::string& line);
    bool read_line(std::string& line, int timeoutMs); //false if nothing arrived in time
};
