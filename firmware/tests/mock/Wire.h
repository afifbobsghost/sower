/* Pretend I2C bus with pretend MPU-6050 */
#pragma once
#include <cstdint>

extern double mockGyroRaw; //pretend gyro, raw counts

struct WireMock {
    uint8_t reg = 0;
    int position = 0;
    uint8_t bytes[2] = {0, 0};
    void begin(int, int) {}
    void setClock(int) {}
    void beginTransmission(int) {}
    void write(uint8_t value) { reg = value; }
    int endTransmission(bool = true) { return 0; }
    int requestFrom(int, int) {
        int16_t value = (int16_t)mockGyroRaw;
        bytes[0] = (uint8_t)(value >> 8);
        bytes[1] = (uint8_t)(value & 0xFF);
        position = 0;
        return 2;
    }
    int read() { return bytes[position++]; }
};
extern WireMock Wire;
