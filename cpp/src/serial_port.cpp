#include "sower/serial_port.hpp"
#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>
#include <stdexcept>

using namespace std;

SerialPort::SerialPort(const string& device, int baud) {
    fd = open(device.c_str(), O_RDWR | O_NOCTTY);
    if (fd < 0) {
        throw runtime_error("cannot open " + device);
    }

    termios settings{};
    tcgetattr(fd, &settings);
    cfmakeraw(&settings);
    speed_t speed = B115200;
    if (baud == 9600) {
        speed = B9600;
    }
    cfsetispeed(&settings, speed);
    cfsetospeed(&settings, speed);
    settings.c_cflag |= CLOCAL | CREAD;
    tcsetattr(fd, TCSANOW, &settings);
    tcflush(fd, TCIOFLUSH);
}

SerialPort::~SerialPort() {
    if (fd >= 0) {
        close(fd);
    }
}

void SerialPort::send_line(const string& line) {
    string text = line + "\n";
    size_t sent = 0;
    while (sent < text.size()) {
        ssize_t n = write(fd, text.c_str() + sent, text.size() - sent);
        if (n <= 0) {
            throw runtime_error("serial write failed");
        }
        sent += n;
    }
}

bool SerialPort::read_line(string& line, int timeoutMs) {
    while (true) {
        size_t end = buffer.find('\n');
        if (end != string::npos) {
            line = buffer.substr(0, end);
            buffer.erase(0, end + 1);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            return true;
        }

        pollfd waiting = {fd, POLLIN, 0};
        if (poll(&waiting, 1, timeoutMs) <= 0) {
            return false;
        }

        char chunk[128];
        ssize_t n = read(fd, chunk, sizeof chunk);
        if (n <= 0) {
            return false;
        }
        buffer.append(chunk, n);
    }
}
