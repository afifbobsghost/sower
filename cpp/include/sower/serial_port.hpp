#pragma once
#include <string>

class SerialPort {
public:
    SerialPort(const std::string& device, int baud = 115200);
    ~SerialPort();
    void send_line(const std::string& line);
    bool read_line(std::string& line, int timeoutMs);

private:
    int fd;
    std::string buffer;
};
