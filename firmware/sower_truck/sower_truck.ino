#include <Arduino.h>
#include <Wire.h>

const int PIN_ESC = 3, PIN_STEER = 4, PIN_GATE = 5;
const int PIN_SDA = 6, PIN_SCL = 7;
const int PIN_RX_STEER = 20, PIN_RX_THR = 10, PIN_RX_MODE = 21;
#define REQUIRE_RC_FOR_AUTO 0
const int RX_AUTO_US = 1700;
const int RX_TIMEOUT_MS = 100;
const int RX_DEADBAND_US = 25;

const float WHEELBASE_M = 0.186f;
const float DELTA_FULL_DEG = 25.0f;
const float DELTA_USE_DEG = 21.0f;

const int STEER_CENTER_US = 1500;
const int STEER_LOCK_US = 400;
const float STEER_SIGN = 1.0f;
const float STEER_SLEW_DEG_S = 300.0f;

#define ESC_ENABLED 1
const int ESC_NEUTRAL_US = 1500;
const int ESC_FWD_US = 1600;
const int ESC_REV_US = 1400;
const int ESC_ARM_MS = 2500;
const int REV_NEUTRAL_MS = 0;
const int REV_STICKY_MS = 400;
const float V_RUN_FWD_MPS = 0.323f;
const float V_RUN_REV_MPS = 0.358f;
const float SPEED_TAU_S = 0.08f;

const int BURST_PERIOD_MS = 450;
const int BURST_MIN_ON_MS = 60;
const float CONTINUOUS_DUTY = 0.90f;
const float V_EPS_MPS = 0.002f;

const float GYRO_Z_SIGN = -1.0f;

const int GATE_CLOSED_US = 1000, GATE_OPEN_US = 1900;
const int GATE_OPEN_MS = 250;
const int DROP_LOCKOUT_MS = 500;

const float CRUISE_MPS = 0.04f;
const float ARC_DELTA_DEG = 18.0f;
const float HOLD_GAIN = 0.6f;
const float HOLD_MAX_DEG = 6.0f;
const float ARC_BACK_EARLY_RAD = 0.02f;
const int SETTLE_MS = 600;
const int SETTLE_SKIP_MS = 250;
const int DIRECTION_PAUSE_MS = 400;
const int MOVE_TIMEOUT_MS = 60000;

const int CONTROL_PERIOD_MS = 10;
const char* VERSION_LINE = "HELLO sower_truck 3";

struct RxChannel {
    int pin;
    volatile uint32_t riseUs;
    volatile uint16_t widthUs;
    volatile uint32_t lastMs;
};

enum SegmentKind { SEG_STRAIGHT, SEG_ARC_OUT, SEG_ARC_BACK };

struct Segment {
    SegmentKind kind;
    int dir;
    float amount;
};

enum State { IDLE, MOVING, SETTLING };

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  #define PWM_ATTACH(pin, ch, freq, bits) ledcAttach(pin, freq, bits)
  #define PWM_WRITE(pin, ch, duty) ledcWrite(pin, duty)
#else
  #define PWM_ATTACH(pin, ch, freq, bits) do { ledcSetup(ch, freq, bits); ledcAttachPin(pin, ch); } while (0)
  #define PWM_WRITE(pin, ch, duty) ledcWrite(ch, duty)
#endif
const int CH_ESC = 0, CH_STEER = 1, CH_GATE = 2;

void pulse_us(int pin, int ch, int us) {
    (void)ch;
    const uint32_t full = (1 << 14) - 1;
    PWM_WRITE(pin, ch, (uint32_t)(((uint64_t)us * full + 10000) / 20000));
}

void esc_us(int us) {
    pulse_us(PIN_ESC, CH_ESC, ESC_ENABLED ? us : ESC_NEUTRAL_US);
}

void gate_us(int us) {
    pulse_us(PIN_GATE, CH_GATE, us);
}

const uint8_t MPU = 0x68;
bool imuOk = false;

void mpu_write(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(MPU);
    Wire.write(reg);
    Wire.write(value);
    Wire.endTransmission();
}

bool mpu_init() {
    Wire.begin(PIN_SDA, PIN_SCL);
    Wire.setClock(400000);
    Wire.beginTransmission(MPU);
    if (Wire.endTransmission() != 0) {
        return false;
    }
    mpu_write(0x6B, 0x01);
    mpu_write(0x1A, 0x03);
    mpu_write(0x1B, 0x08);
    return true;
}

bool mpu_read_gyro_z(float& rate) {
    Wire.beginTransmission(MPU);
    Wire.write(0x47);
    if (Wire.endTransmission(false) != 0) {
        return false;
    }
    if (Wire.requestFrom((int)MPU, 2) != 2) {
        return false;
    }
    uint8_t high = Wire.read();
    uint8_t low = Wire.read();
    rate = GYRO_Z_SIGN * (int16_t)((high << 8) | low) / 65.5f * (float)M_PI / 180.0f;
    return true;
}

RxChannel rxSteer = {PIN_RX_STEER, 0, 0, 0};
RxChannel rxThrottle = {PIN_RX_THR, 0, 0, 0};
RxChannel rxMode = {PIN_RX_MODE, 0, 0, 0};

void IRAM_ATTR rx_edge(RxChannel* channel) {
    const uint32_t t = micros();
    if (digitalRead(channel->pin)) {
        channel->riseUs = t;
        return;
    }
    const uint32_t width = t - channel->riseUs;
    if (width >= 800 && width <= 2200) {
        channel->widthUs = (uint16_t)width;
        channel->lastMs = millis();
    }
}

void IRAM_ATTR isr_rx_steer() { rx_edge(&rxSteer); }
void IRAM_ATTR isr_rx_throttle() { rx_edge(&rxThrottle); }
void IRAM_ATTR isr_rx_mode() { rx_edge(&rxMode); }

bool rx_fresh(const RxChannel& channel, uint32_t now) {
    return channel.widthUs != 0 && (now - channel.lastMs) < (uint32_t)RX_TIMEOUT_MS;
}

int rx_us(RxChannel& channel) {
    noInterrupts();
    int width = channel.widthUs;
    interrupts();
    return width;
}

float wantedSpeed = 0;
float wantedWheelDeg = 0;
float wheelDeg = 0;
float speedEst = 0;
double dist_m = 0;
float heading_rad = 0;
float gyroBias_rad_s = 0;
int dirApplied = 0;
uint32_t neutralSince = 0, lastReverseMs = 0, burstStart = 0, bootMs = 0;
bool autoMode = false;

uint32_t lastDropMs = 0, gateCloseAt = 0;
bool gateOpen = false, dropReply = false;

State state = IDLE;
bool started = false, firstNext = true, goTest = false;
int cols = 0, rows = 0, spot = 0;
float spacing_m = 0, rowSpacing_m = 0;
float idleWheelDeg = 0;
Segment plan[3];
int planCount = 0, planIndex = 0;
double segStart_m = 0;
uint32_t moveStartMs = 0, pauseUntilMs = 0, settleStartMs = 0;
double biasSum = 0;
int biasCount = 0;

char inputLine[64];
int inputLength = 0;

void start_drop() {
    uint32_t now = millis();
    if (gateOpen || now - lastDropMs < DROP_LOCKOUT_MS) {
        return;
    }
    gate_us(GATE_OPEN_US);
    gateOpen = true;
    gateCloseAt = now + GATE_OPEN_MS;
    lastDropMs = now;
    dropReply = true;
}

int burst_direction(uint32_t now, float speed) {
    if (fabsf(speed) < V_EPS_MPS) {
        burstStart = now;
        return 0;
    }

    int dir = speed > 0 ? 1 : -1;
    float vRun = dir > 0 ? V_RUN_FWD_MPS : V_RUN_REV_MPS;
    float duty = fabsf(speed) / vRun;
    if (duty >= CONTINUOUS_DUTY) {
        return dir;
    }

    float onMs = duty * BURST_PERIOD_MS;
    if (onMs < BURST_MIN_ON_MS) {
        onMs = BURST_MIN_ON_MS;
    }
    uint32_t t = (now - burstStart) % BURST_PERIOD_MS;
    return (t < (uint32_t)onMs) ? dir : 0;
}

int apply_reverse_rule(int want, uint32_t now) {
    if (want >= 0) {
        return want;
    }
    bool stillInReverse = (now - lastReverseMs) < (uint32_t)REV_STICKY_MS;
    if (stillInReverse || dirApplied < 0) {
        return -1;
    }
    if (dirApplied == 0 && (now - neutralSince) >= (uint32_t)REV_NEUTRAL_MS) {
        return -1;
    }
    return 0;
}

void begin_settling(uint32_t now) {
    state = SETTLING;
    settleStartMs = now;
    biasSum = 0;
    biasCount = 0;
    wantedSpeed = 0;
}

void begin_moving(uint32_t now) {
    planIndex = 0;
    segStart_m = dist_m;
    moveStartMs = now;
    pauseUntilMs = 0;
    state = MOVING;
}

void plan_next_spot() {
    int row = spot / cols;
    int along = spot % cols;

    if (along != 0) {
        plan[0] = {SEG_STRAIGHT, (row % 2 == 0) ? 1 : -1, spacing_m};
        planCount = 1;
        return;
    }

    int prevDir = ((row - 1) % 2 == 0) ? 1 : -1;
    float radius = WHEELBASE_M / tanf(ARC_DELTA_DEG * (float)M_PI / 180.0f);
    float theta = acosf(1.0f - (rowSpacing_m / 2.0f) / radius);
    plan[0] = {SEG_ARC_OUT, prevDir, theta};
    plan[1] = {SEG_ARC_BACK, prevDir, 0};
    plan[2] = {SEG_STRAIGHT, -prevDir, 2.0f * radius * sinf(theta)};
    planCount = 3;
}

void abort_move(const char* why) {
    state = IDLE;
    wantedSpeed = 0;
    goTest = false;
    Serial.print("ABORT ");
    Serial.println(why);
}

void mission_step(uint32_t now) {
    if (state == IDLE) {
        wantedSpeed = 0;
        wantedWheelDeg = idleWheelDeg;
        return;
    }

    if (state == SETTLING) {
        wantedSpeed = 0;
        wantedWheelDeg = 0;
        uint32_t t = now - settleStartMs;

        if (t >= (uint32_t)SETTLE_SKIP_MS) {
            float rate;
            if (imuOk && mpu_read_gyro_z(rate)) {
                biasSum += rate;
                biasCount++;
            }
        }

        if (t >= (uint32_t)SETTLE_MS) {
            if (biasCount > 10 && fabsf(biasSum / biasCount) < 0.1f) {
                gyroBias_rad_s = biasSum / biasCount;
            }
            state = IDLE;
            if (goTest) {
                goTest = false;
                Serial.print("DONE ");
                Serial.println((int)(1000.0 * (dist_m - segStart_m)));
            } else {
                Serial.print("ARRIVED ");
                Serial.println(spot);
            }
        }
        return;
    }

    if (now - moveStartMs > (uint32_t)MOVE_TIMEOUT_MS) {
        abort_move("timeout");
        return;
    }
    if ((int32_t)(now - pauseUntilMs) < 0) {
        wantedSpeed = 0;
        wantedWheelDeg = 0;
        return;
    }

    const Segment& seg = plan[planIndex];
    bool done = false;

    if (seg.kind == SEG_STRAIGHT) {
        float progress = (float)(dist_m - segStart_m) * seg.dir;
        float coast = fabsf(speedEst) * SPEED_TAU_S;
        done = progress + coast >= seg.amount;
        wantedSpeed = seg.dir * CRUISE_MPS;
        float delta = -HOLD_GAIN * heading_rad * 180.0f / (float)M_PI * seg.dir;
        wantedWheelDeg = constrain(delta, -HOLD_MAX_DEG, HOLD_MAX_DEG);
    } else if (seg.kind == SEG_ARC_OUT) {
        done = seg.dir * heading_rad >= seg.amount;
        wantedSpeed = seg.dir * CRUISE_MPS;
        wantedWheelDeg = ARC_DELTA_DEG;
    } else {
        done = seg.dir * heading_rad <= ARC_BACK_EARLY_RAD;
        wantedSpeed = seg.dir * CRUISE_MPS;
        wantedWheelDeg = -ARC_DELTA_DEG;
    }

    if (!done) {
        return;
    }

    planIndex++;
    if (planIndex >= planCount) {
        begin_settling(now);
        return;
    }
    segStart_m = dist_m;
    if (plan[planIndex].dir != seg.dir) {
        pauseUntilMs = now + DIRECTION_PAUSE_MS;
    }
}

void handle_line(const char* line) {
    uint32_t now = millis();
    int a, b;
    float x, y;

    if (strcmp(line, "HELLO") == 0) {
        Serial.println(VERSION_LINE);
    } else if (sscanf(line, "START %d %d %f %f", &a, &b, &x, &y) == 4) {
        if (state != IDLE) {
            Serial.println("ERR busy");
            return;
        }
        if (a < 1 || b < 1) {
            Serial.println("ERR bad route");
            return;
        }
        cols = a;
        rows = b;
        spacing_m = x / 1000.0f;
        rowSpacing_m = y / 1000.0f;
        spot = 0;
        started = true;
        firstNext = true;
        heading_rad = 0;
        Serial.println("OK");
    } else if (strcmp(line, "NEXT") == 0) {
        if (!started) {
            Serial.println("ERR send START first");
            return;
        }
        if (state != IDLE) {
            Serial.println("ERR busy");
            return;
        }
        if (!autoMode) {
            Serial.println("ERR manual mode");
            return;
        }
        if (firstNext) {
            firstNext = false;
            begin_settling(now);
            return;
        }
        if (spot + 1 >= cols * rows) {
            Serial.println("END");
            return;
        }
        spot++;
        plan_next_spot();
        begin_moving(now);
    } else if (strcmp(line, "DROP") == 0) {
        if (state != IDLE) {
            Serial.println("ERR busy");
            return;
        }
        start_drop();
        if (!dropReply) {
            Serial.println("ERR gate busy");
        }
    } else if (strcmp(line, "STOP") == 0) {
        state = IDLE;
        wantedSpeed = 0;
        goTest = false;
        idleWheelDeg = 0;
        Serial.println("OK");
    } else if (sscanf(line, "GO %f", &x) == 1) {
        if (state != IDLE) {
            Serial.println("ERR busy");
            return;
        }
        if (!autoMode) {
            Serial.println("ERR manual mode");
            return;
        }
        plan[0] = {SEG_STRAIGHT, x >= 0 ? 1 : -1, fabsf(x) / 1000.0f};
        planCount = 1;
        goTest = true;
        begin_moving(now);
    } else if (sscanf(line, "STEER %f", &x) == 1) {
        idleWheelDeg = constrain(x, -DELTA_USE_DEG, DELTA_USE_DEG);
        Serial.println("OK");
    } else if (strcmp(line, "GYRO") == 0) {
        Serial.print("GYRO ");
        Serial.print(gyroBias_rad_s * 180.0f / (float)M_PI);
        Serial.print(" ");
        Serial.println(heading_rad * 180.0f / (float)M_PI);
    } else {
        Serial.println("ERR unknown command");
    }
}

void control_step() {
    const float dt = CONTROL_PERIOD_MS / 1000.0f;
    const uint32_t now = millis();

    float rate;
    if (imuOk && mpu_read_gyro_z(rate)) {
        heading_rad += (rate - gyroBias_rad_s) * dt;
    }

    bool armed = (now - bootMs) > (uint32_t)ESC_ARM_MS;

    bool modeFresh = rx_fresh(rxMode, now);
    bool wantAuto = modeFresh && rx_us(rxMode) > RX_AUTO_US;
#if !REQUIRE_RC_FOR_AUTO
    if (!modeFresh) {
        wantAuto = true;
    }
#endif
    if (wantAuto != autoMode) {
        autoMode = wantAuto;
        burstStart = now;
    }
    if (!autoMode && state != IDLE) {
        abort_move("manual");
    }

    if (autoMode && armed) {
        mission_step(now);
    } else {
        wantedSpeed = 0;
        wantedWheelDeg = 0;
    }

    if (gateOpen && (int32_t)(now - gateCloseAt) >= 0) {
        gate_us(GATE_CLOSED_US);
        gateOpen = false;
        if (dropReply) {
            Serial.println("DROPPED");
            dropReply = false;
        }
    }

    int dir, escOut;
    if (autoMode) {
        dir = apply_reverse_rule(burst_direction(now, wantedSpeed), now);
        escOut = ESC_NEUTRAL_US;
        if (dir > 0) {
            escOut = ESC_FWD_US;
        } else if (dir < 0) {
            escOut = ESC_REV_US;
        }
    } else {
        escOut = ESC_NEUTRAL_US;
        if (armed && rx_fresh(rxThrottle, now)) {
            int u = rx_us(rxThrottle);
            if (abs(u - ESC_NEUTRAL_US) > RX_DEADBAND_US) {
                escOut = constrain(u, 1000, 2000);
            }
        }
        dir = 0;
        if (escOut > ESC_NEUTRAL_US) {
            dir = 1;
        } else if (escOut < ESC_NEUTRAL_US) {
            dir = -1;
        }
    }
    if (dir == 0 && dirApplied != 0) {
        neutralSince = now;
    }
    if (dir < 0) {
        lastReverseMs = now;
    }
    dirApplied = dir;
    esc_us(escOut);

    float target = 0.0f;
    if (dir > 0) {
        target = V_RUN_FWD_MPS;
    } else if (dir < 0) {
        target = -V_RUN_REV_MPS;
    }
    speedEst += (target - speedEst) * (dt / SPEED_TAU_S);
    dist_m += speedEst * dt;

    if (autoMode) {
        float delta = constrain(wantedWheelDeg, -DELTA_USE_DEG, DELTA_USE_DEG);
        float step = STEER_SLEW_DEG_S * dt;
        wheelDeg += constrain(delta - wheelDeg, -step, step);
        pulse_us(PIN_STEER, CH_STEER, STEER_CENTER_US + (int)(STEER_SIGN * wheelDeg / DELTA_FULL_DEG * STEER_LOCK_US));
    } else {
        int us = STEER_CENTER_US;
        if (rx_fresh(rxSteer, now)) {
            us = constrain(rx_us(rxSteer), STEER_CENTER_US - STEER_LOCK_US - 100, STEER_CENTER_US + STEER_LOCK_US + 100);
        }
        pulse_us(PIN_STEER, CH_STEER, us);
        wheelDeg = (us - STEER_CENTER_US) * DELTA_FULL_DEG / (STEER_SIGN * STEER_LOCK_US);
    }
}

void setup() {
    Serial.begin(115200);
    bootMs = millis();
    PWM_ATTACH(PIN_ESC, CH_ESC, 50, 14);
    PWM_ATTACH(PIN_STEER, CH_STEER, 50, 14);
    PWM_ATTACH(PIN_GATE, CH_GATE, 50, 14);
    pulse_us(PIN_ESC, CH_ESC, ESC_NEUTRAL_US);
    pulse_us(PIN_STEER, CH_STEER, STEER_CENTER_US);
    gate_us(GATE_CLOSED_US);

    pinMode(PIN_RX_STEER, INPUT);
    pinMode(PIN_RX_THR, INPUT);
    pinMode(PIN_RX_MODE, INPUT);
    attachInterrupt(digitalPinToInterrupt(PIN_RX_STEER), isr_rx_steer, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_RX_THR), isr_rx_throttle, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_RX_MODE), isr_rx_mode, CHANGE);
    imuOk = mpu_init();
}

void loop() {
    static uint32_t nextControl = 0;

    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\n') {
            inputLine[inputLength] = 0;
            if (inputLength > 0) {
                handle_line(inputLine);
            }
            inputLength = 0;
        } else if (c != '\r' && inputLength < (int)sizeof(inputLine) - 1) {
            inputLine[inputLength] = c;
            inputLength++;
        }
    }

    uint32_t now = millis();
    if ((int32_t)(now - nextControl) >= 0) {
        nextControl = now + CONTROL_PERIOD_MS;
        control_step();
    }
}
