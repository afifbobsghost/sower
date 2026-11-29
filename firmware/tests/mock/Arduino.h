/* Pretend Arduino to compile sower_truck.ino on PC */
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#define IRAM_ATTR
#define ESP_ARDUINO_VERSION_MAJOR 3
#define INPUT 0
#define CHANGE 1
#define constrain(x, a, b) ((x) < (a) ? (a) : ((x) > (b) ? (b) : (x)))

extern uint32_t mockMs; //pretend clock, ms
inline uint32_t millis() { return mockMs; }
inline uint32_t micros() { return mockMs * 1000; }
inline void pinMode(int, int) {}
inline int digitalRead(int) { return 0; }
inline int digitalPinToInterrupt(int pin) { return pin; }
inline void attachInterrupt(int, void (*)(), int) {}
inline void noInterrupts() {}
inline void interrupts() {}

extern int mockPulseUs[40]; //last pulse width per pin
inline bool ledcAttach(int, int, int) { return true; }
inline void ledcWrite(int pin, uint32_t duty) { mockPulseUs[pin] = (int)(duty * 20000.0 / 16383.0 + 0.5); }

//serial, input is from Pi, output is from truck
struct SerialMock {
    std::string in, out;
    void begin(int) {}
    int available() { return (int)in.size(); }
    int read() {
        int c = in[0];
        in.erase(0, 1);
        return c;
    }
    void print(const char* text) { out += text; }
    void print(int value) { out += std::to_string(value); }
    void print(float value) {
        char buffer[32];
        snprintf(buffer, sizeof buffer, "%.3f", value);
        out += buffer;
    }
    void println(const char* text) { out += text; out += '\n'; }
    void println(int value) { out += std::to_string(value) + '\n'; }
};
extern SerialMock Serial;
