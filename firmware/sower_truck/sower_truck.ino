/* Truck firmware, XIAO ESP32-C3 on RC truck. Pi decides where to plant, this does all driving and the seed gate */
//Pi and truck talk with short lines of text over usb at 115200 baud
//
//   Pi to truck                                          truck to Pi
//   HELLO                                                HELLO sower_truck 3
//   START <cols> <rows> <spacing_mm> <rowSpacing_mm>     OK            truck is on spot 0 with the gate over it
//   NEXT                                                 ARRIVED <n>   standing on spot n, or END or ABORT <why>
//   DROP                                                 DROPPED
//   STOP                                                 OK
//   GO <mm>      drive straight, + forward, - back      DONE <virtual mm>    to calibrate, see below
//   STEER <deg>  hold the wheels at this angle           OK                   to check the steering, STEER 0 lets go
//   SET <name> <value>  names FWD REV ON PERIOD CRUISE SCALE CENTER   OK     lost at power off, put them in settings.txt
//   GYRO         gyro bias and heading                   GYRO <bias deg/s> <heading deg> imu_ok or imu_missing
//   IMU          look for the gyro again, show reading   IMU found at 0x68 or IMU missing
//anything else gets ERR <why>, test by hand in the Arduino Serial Monitor with Newline set
//
//route, spots are visited in rows, row 0 forward, row 1 in reverse, row 2 forward and so on, truck always points the same way
//at the end of a row it drives an S-curve with two arcs that moves it one row sideways, then backs up or goes forward to the first spot of the next row
//the arcs need free space past both ends of the rows, about 0.4 m
//
//where it is, there are no wheel sensors so distance is virtual, it is the speed the ESC was running times the time, speed is calibrated with V_RUN_*
//direction comes from the gyro MPU-6050, after every move the truck stands still and the gyro bias is measured so drift cannot build up
//
//calibrate on the ground with room to drive, send GO 1000, measure the real distance in mm, then SET SCALE <real / virtual>
//if the truck only twitches make the pushes longer first, SET ON 200 and SET PERIOD 1600, try SET FWD 1620 if it still barely moves
//old way is V_RUN_new = V_RUN_old * real / virtual, only good for continuous driving
//do it for forward and reverse with GO -1000, flip STEER_SIGN or GYRO_Z_SIGN if the truck steers or the gyro reads the wrong way
//send GYRO then turn the truck left by hand, the heading must go up
//
//safety, nothing but 1500 us neutral leaves the ESC pin until it has been armed for ESC_ARM_MS, flip the radio switch to MANUAL or turn the
//transmitter off and the truck is yours at once, the move is aborted, wheels OFF THE GROUND for every first test
//do not power the ESC from the XIAO, only the ESC signal and GND
//
//Arduino IDE, board XIAO_ESP32C3, Tools > USB CDC On Boot > Enabled, then the board shows up as /dev/ttyACM0 on the Pi, no libraries needed
//
//   XIAO pin  GPIO   use
//   D1        3      ESC signal, the signal wire of the ESC 3 pin lead
//   D2        4      steering servo signal
//   D3        5      seed gate servo signal
//   D4        6      MPU-6050 SDA
//   D5        7      MPU-6050 SCL
//   D7        20     radio receiver CH1 steering in      each radio wire goes through a 4.7k + 5.6k divider
//   D10       10     radio receiver CH2 throttle in      because the ESP32-C3 is not 5 V tolerant
//   D6        21     radio receiver CH3 mode switch in
//GPIO 8 and 9 are boot pins, not used
//
//modes, radio switch on CH3
//  MANUAL is switch low or no radio signal, the sticks drive the truck and the Pi is ignored, also the safe state
//  AUTO is switch high, the Pi commands drive the truck, with IGNORE_RC_MODE 1 the switch is skipped and it is always AUTO
#include <Arduino.h>
#include <Wire.h>

//YOUR TRUCK, edit this block only
const int PIN_ESC = 3, PIN_STEER = 4, PIN_GATE = 5;
const int PIN_SDA = 6, PIN_SCL = 7;
const int PIN_RX_STEER = 20, PIN_RX_THR = 10, PIN_RX_MODE = 21; //radio receiver CH1, CH2, CH3 through dividers
#define REQUIRE_RC_FOR_AUTO 0 //1 AUTO only with live radio switch, use on truck, 0 no radio and Pi always in control, desk tests with NO motors
#define IGNORE_RC_MODE 1 //1 radio mode switch is ignored and Pi is always in control, stray radio pulses caused ABORT manual, power switch is the only stop
const int RX_AUTO_US = 1700; //CH3 above this is AUTO
const int RX_TIMEOUT_MS = 100; //no pulse this long means radio lost, MANUAL and neutral
const int RX_DEADBAND_US = 25; //throttle within this of 1500 is neutral

//geometry measured on truck
const float WHEELBASE_M = 0.186f;
const float DELTA_FULL_DEG = 25.0f; //steering lock at full servo travel, from 994 mm turning circle
const float DELTA_USE_DEG = 21.0f; //never ask for more

//steering servo, calibrate on bench with wheels off ground
const int STEER_CENTER_US = 1500; //pulse for wheels straight, SET CENTER changes it while running
const int STEER_LOCK_US = 400; //us from centre to full lock
const float STEER_SIGN = 1.0f; //+1 longer pulse steers left, flip if wrong way
const float STEER_SLEW_DEG_S = 300.0f; //max wheel angle rate

//ESC
#define ESC_ENABLED 1 //0 keeps ESC at neutral, for steering and gate tests
const int ESC_NEUTRAL_US = 1500;
const int ESC_FWD_US = 1600; //lowest pulse that drives reliably, 1590 hitches
const int ESC_REV_US = 1400; //same for reverse
const int ESC_ARM_MS = 2500; //neutral at power up to arm
const int REV_NEUTRAL_MS = 0; //neutral needed before reverse
const int REV_STICKY_MS = 400; //short neutral gaps in a reverse run skip the wait
const float V_RUN_FWD_MPS = 0.323f; //measured speed at ESC_FWD_US, recalibrate with GO 1000
const float V_RUN_REV_MPS = 0.358f; //measured speed at ESC_REV_US, recalibrate with GO -1000
const float SPEED_TAU_S = 0.08f; //how fast truck gains or loses speed

//burst driving, average speed is wanted speed
const int BURST_PERIOD_MS = 450; //0.04 m/s needs about 60 ms on
const int BURST_MIN_ON_MS = 60; //shorter does not move drivetrain
const float CONTINUOUS_DUTY = 0.90f; //above this just drive continuously
const float V_EPS_MPS = 0.002f; //below this is stopped

//gyro
const float GYRO_Z_SIGN = -1.0f; //+1 means a left turn counter-clockwise from above reads positive

//seed gate servo
const int GATE_CLOSED_US = 1000, GATE_OPEN_US = 1900;
const int GATE_OPEN_MS = 250;
const int DROP_LOCKOUT_MS = 500;

//driving between spots
const float CRUISE_MPS = 0.04f; //speed between spots
const float ARC_DELTA_DEG = 18.0f; //wheel angle in S-curve, arc radius is WHEELBASE_M / tan of this
const float HOLD_GAIN = 0.6f; //straight driving, deg wheel per deg heading error
const float HOLD_MAX_DEG = 6.0f; //max
const float ARC_BACK_EARLY_RAD = 0.02f; //end 2nd arc early, wheels need time to straighten
const int SETTLE_MS = 600; //stand still after move, gyro bias is measured in the last part
const int SETTLE_SKIP_MS = 250; //wait after rolling stops before measuring
const int DIRECTION_PAUSE_MS = 400; //stand still before changing direction
const int MOVE_TIMEOUT_MS = 180000; //longer move is aborted

//you should not need to edit below
const int CONTROL_PERIOD_MS = 10;
const char* VERSION_LINE = "HELLO sower_truck 3";

//before first function, Arduino IDE puts prototypes above it
struct RxChannel {
    int pin;
    volatile uint32_t riseUs; //volatile tells compiler an interrupt can change this at any time, so always re-read it
    volatile uint16_t widthUs;
    volatile uint32_t lastMs;
};

//a move is a list of segments, a straight line or an arc out then an arc back for the S-curve
enum SegmentKind { SEG_STRAIGHT, SEG_ARC_OUT, SEG_ARC_BACK };

struct Segment {
    SegmentKind kind;
    int dir; //+1 forward, -1 reverse
    float amount; //metres, radians for first arc
};

//state machine, truck is always in exactly one state
//IDLE waits for a command, MOVING drives the plan, SETTLING stands still and measures the gyro bias
enum State { IDLE, MOVING, SETTLING };

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  //PWM is a pulse train, ESC and servos read the pulse width of 1000 to 2000 us as their command
  //ESP32 makes PWM with the LEDC hardware, newer Arduino core 3 has a different function name than core 2
  //these macros hide that so the rest of the code is the same for both
  #define PWM_ATTACH(pin, ch, freq, bits) ledcAttach(pin, freq, bits)
  #define PWM_WRITE(pin, ch, duty) ledcWrite(pin, duty)
#else
  #define PWM_ATTACH(pin, ch, freq, bits) do { ledcSetup(ch, freq, bits); ledcAttachPin(pin, ch); } while (0)
  #define PWM_WRITE(pin, ch, duty) ledcWrite(ch, duty)
#endif
const int CH_ESC = 0, CH_STEER = 1, CH_GATE = 2;

//50 Hz servo pulse, 14 bit
void pulse_us(int pin, int ch, int us) {
    (void)ch; //only for Arduino core 2 macro
    //servo PWM is 50 Hz, one pulse every 20000 us
    //14 bit means the pulse width is a number from 0 to 16383, so duty = us / 20000 * 16383
    const uint32_t full = (1 << 14) - 1;
    PWM_WRITE(pin, ch, (uint32_t)(((uint64_t)us * full + 10000) / 20000)); //rounded
}

void esc_us(int us) {
    pulse_us(PIN_ESC, CH_ESC, ESC_ENABLED ? us : ESC_NEUTRAL_US);
}

void gate_us(int us) {
    pulse_us(PIN_GATE, CH_GATE, us);
}

//gyro MPU-6050 with raw registers
//MPU-6050 gyro talks over I2C which is two wires, SDA data and SCL clock, shared by devices
//every device has an address, 0x68 here, and registers we read and write by number
uint8_t MPU = 0x68; //0x68 when the AD0 pin is low, 0x69 when it is high, mpu_init tries both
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
    bool found = false;
    for (uint8_t address = 0x68; address <= 0x69 && !found; address++) { //try both addresses
        MPU = address;
        Wire.beginTransmission(MPU);
        found = (Wire.endTransmission() == 0); //0 means something answered
    }
    if (!found) {
        return false;
    }
    mpu_write(0x6B, 0x01); //register 0x6B wakes the chip because it starts asleep and uses its gyro clock
    mpu_write(0x1A, 0x03); //register 0x1A, low-pass filter on, cuts vibration noise
    mpu_write(0x1B, 0x08); //register 0x1B, 0x08 is +-500 deg/s range
    return true;
}

//turn rate rad/s, + is left
bool mpu_read_gyro_z(float& rate) {
    Wire.beginTransmission(MPU);
    Wire.write(0x47); //0x47 is where the gyro z reading starts, 2 bytes high then low
    if (Wire.endTransmission(false) != 0) {
        return false;
    }
    if (Wire.requestFrom((int)MPU, 2) != 2) {
        return false;
    }
    uint8_t high = Wire.read();
    uint8_t low = Wire.read();
    rate = GYRO_Z_SIGN * (int16_t)((high << 8) | low) / 65.5f * (float)M_PI / 180.0f; //join 2 bytes into one signed number, /65.5 gives deg/s at this range, then to rad/s
    return true;
}

//radio inputs, pulse width of 1000 to 2000 us for 3 channels
RxChannel rxSteer = {PIN_RX_STEER, 0, 0, 0};
RxChannel rxThrottle = {PIN_RX_THR, 0, 0, 0};
RxChannel rxMode = {PIN_RX_MODE, 0, 0, 0};

//interrupt, runs by itself the moment the radio pin changes, no polling needed
//time between rising and falling edge is the pulse width, which is the stick position
//IRAM_ATTR keeps the code in fast memory, interrupts must be short
void IRAM_ATTR rx_edge(RxChannel* channel) {
    const uint32_t t = micros();
    if (digitalRead(channel->pin)) { //rising edge, pulse starts
        channel->riseUs = t;
        return;
    }
    const uint32_t width = t - channel->riseUs; //falling edge, pulse ends
    if (width >= 800 && width <= 2200) { //ignore glitches, real radio pulses are about 1000 to 2000 us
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
    noInterrupts(); //pause interrupts so the 16 bit value cannot change halfway through the read
    int width = channel.widthUs;
    interrupts();
    return width;
}

//truck state
float wantedSpeed = 0; //wanted average speed, signed m/s
float wantedWheelDeg = 0; //wanted wheel angle, + is left
float wheelDeg = 0; //wheel angle sent to servo, slew limited
float speedEst = 0; //virtual speed in m/s signed after lag, no wheel sensor so it is estimated from the ESC output
double dist_m = 0; //virtual distance, the speed added up each step which is integration, not measured
float heading_rad = 0; //gyro turn rate added up each step which is integration gives the angle, + is turned left
float gyroBias_rad_s = 0; //gyro reads a small turn rate even when still which is bias, measured while standing and subtracted so heading does not drift
int dirApplied = 0; //-1, 0 or +1, what ESC pin does now
uint32_t neutralSince = 0, lastReverseMs = 0, burstStart = 0, bootMs = 0;
bool autoMode = false;

//gate
uint32_t lastDropMs = 0, gateCloseAt = 0;
bool gateOpen = false, dropReply = false;

//mission
State state = IDLE;
bool started = false, firstNext = true, goTest = false;
int cols = 0, rows = 0, spot = 0;
float spacing_m = 0, rowSpacing_m = 0;
float idleWheelDeg = 0; //set by STEER command
Segment plan[3];
int planCount = 0, planIndex = 0;
double segStart_m = 0;
uint32_t moveStartMs = 0, pauseUntilMs = 0, settleStartMs = 0;
double biasSum = 0;
int biasCount = 0;

//serial input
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

//which way to drive ESC now, makes burst pattern for slow speeds
//can be changed while running with the SET command, start at the values above
int escFwdUs = ESC_FWD_US, escRevUs = ESC_REV_US;
int burstOnMs = BURST_MIN_ON_MS, burstPeriodMs = BURST_PERIOD_MS;
float cruiseMps = CRUISE_MPS;
int steerCenterUs = STEER_CENTER_US; //straight ahead pulse, can be changed with SET CENTER
float distScale = 1.0f; //real distance / virtual distance, fixes the virtual distance for the real truck

//ESC cannot go slower than ESC_FWD_US reliably, so for slow speeds it pulses on and off
//duty = wanted speed / full speed, on for that share of each BURST_PERIOD_MS, so the average speed is right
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

    float onMs = duty * burstPeriodMs;
    if (onMs < burstOnMs) {
        onMs = burstOnMs;
    }
    uint32_t t = (now - burstStart) % burstPeriodMs; //time inside the current burst cycle, % wraps around
    return (t < (uint32_t)onMs) ? dir : 0;
}

//reverse needs short neutral first, returns allowed direction
int apply_reverse_rule(int want, uint32_t now) { //many ESCs brake first, reverse needs a neutral gap before it engages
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
    return 0; //wait in neutral
}

//mission, plan of up to 3 segments per move, done in order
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

//plans move from current spot to next
void plan_next_spot() {
    int row = spot / cols; //spot truck is going to
    int along = spot % cols;

    if (along != 0) { //next spot in same row
        plan[0] = {SEG_STRAIGHT, (row % 2 == 0) ? 1 : -1, spacing_m};
        planCount = 1;
        return;
    }

    //first spot of new row, S-curve in direction truck was going, then back to end of previous row
    int prevDir = ((row - 1) % 2 == 0) ? 1 : -1;
    float radius = WHEELBASE_M / tanf(ARC_DELTA_DEG * (float)M_PI / 180.0f); //Ackermann steering, turn radius is wheelbase / tan of wheel angle
    float theta = acosf(1.0f - (rowSpacing_m / 2.0f) / radius); //an arc turning by theta sideways moves radius * (1 - cos theta), solve for theta so it moves half a row
    plan[0] = {SEG_ARC_OUT, prevDir, theta};
    plan[1] = {SEG_ARC_BACK, prevDir, 0};
    plan[2] = {SEG_STRAIGHT, -prevDir, 2.0f * radius * sinf(theta)}; //after the S-curve drive back to the first spot, forward distance of the two arcs is 2 * radius * sin(theta)
    planCount = 3;
}

void abort_move(const char* why) {
    state = IDLE;
    wantedSpeed = 0;
    goTest = false;
    Serial.print("ABORT ");
    Serial.println(why);
}

//every control step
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

        if (t >= (uint32_t)SETTLE_SKIP_MS) { //stopped rolling, measure gyro bias
            float rate;
            if (imuOk && mpu_read_gyro_z(rate)) {
                biasSum += rate;
                biasCount++;
            }
        }

        if (t >= (uint32_t)SETTLE_MS) {
            if (biasCount > 10 && fabsf(biasSum / biasCount) < 0.1f) { //only trust sane value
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

    //MOVING
    if (now - moveStartMs > (uint32_t)MOVE_TIMEOUT_MS) {
        abort_move("timeout");
        return;
    }
    if ((int32_t)(now - pauseUntilMs) < 0) { //time compare as signed difference, still right when millis() wraps after 49 days
        wantedSpeed = 0;
        wantedWheelDeg = 0;
        return;
    }

    const Segment& seg = plan[planIndex];
    bool done = false;

    if (seg.kind == SEG_STRAIGHT) {
        float progress = (float)(dist_m - segStart_m) * seg.dir;
        float coast = fabsf(speedEst) * SPEED_TAU_S * distScale; //truck keeps rolling after ESC goes neutral, stop early by that distance
        done = progress + coast >= seg.amount;
        wantedSpeed = seg.dir * cruiseMps;
        float delta = -HOLD_GAIN * heading_rad * 180.0f / (float)M_PI * seg.dir; //proportional control, steer against the heading error, bigger error means bigger steering
        wantedWheelDeg = constrain(delta, -HOLD_MAX_DEG, HOLD_MAX_DEG); //constrain clamps to the range
    } else if (seg.kind == SEG_ARC_OUT) {
        done = seg.dir * heading_rad >= seg.amount;
        wantedSpeed = seg.dir * cruiseMps;
        wantedWheelDeg = ARC_DELTA_DEG;
    } else { //SEG_ARC_BACK
        done = seg.dir * heading_rad <= ARC_BACK_EARLY_RAD;
        wantedSpeed = seg.dir * cruiseMps;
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
    if (plan[planIndex].dir != seg.dir) { //stop before changing direction
        pauseUntilMs = now + DIRECTION_PAUSE_MS;
    }
}

//commands from Pi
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
        if (firstNext) { //already on spot 0, settle and measure gyro bias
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
    } else if (strncmp(line, "SET ", 4) == 0) { //SET name value, change a setting without flashing
        char name[12];
        if (state != IDLE) {
            Serial.println("ERR busy");
            return;
        }
        if (sscanf(line, "SET %11s %f", name, &x) != 2) {
            Serial.println("ERR bad SET");
            return;
        }
        if (strcmp(name, "FWD") == 0 && x >= 1520 && x <= 1800) {
            escFwdUs = (int)x;
        } else if (strcmp(name, "REV") == 0 && x >= 1200 && x <= 1480) {
            escRevUs = (int)x;
        } else if (strcmp(name, "ON") == 0 && x >= 20 && x <= 1000) {
            burstOnMs = (int)x; //shortest push of the motor
        } else if (strcmp(name, "PERIOD") == 0 && x >= 100 && x <= 5000) {
            burstPeriodMs = (int)x; //one push and one rest
        } else if (strcmp(name, "CRUISE") == 0 && x >= 0.01f && x <= 0.5f) {
            cruiseMps = x;
        } else if (strcmp(name, "CENTER") == 0 && x >= 1300 && x <= 1700) {
            steerCenterUs = (int)x; //wheels straight, 1500 is the middle
        } else if (strcmp(name, "SCALE") == 0 && x >= 0.05f && x <= 20.0f) {
            distScale = x;
        } else {
            Serial.println("ERR unknown or out of range");
            return;
        }
        Serial.println("OK");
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
        Serial.print(heading_rad * 180.0f / (float)M_PI);
        Serial.println(imuOk ? " imu_ok" : " imu_missing"); //imu_missing means the gyro was not found, heading will not move
    } else if (strcmp(line, "IMU") == 0) { //look for the gyro again and show a raw reading
        imuOk = mpu_init();
        float rate = 0;
        bool readOk = imuOk && mpu_read_gyro_z(rate);
        Serial.print(imuOk ? "IMU found at 0x" : "IMU missing, check wires 3V3 GND SDA(D4) SCL(D5)");
        if (imuOk) {
            Serial.print(MPU == 0x68 ? "68" : "69");
            Serial.print(readOk ? " turn rate deg/s " : " read failed ");
            Serial.print(rate * 180.0f / (float)M_PI);
        }
        Serial.println(" ");
    } else {
        Serial.println("ERR unknown command");
    }
}

//control loop every 10 ms, mission to ESC and steering
void control_step() {
    static uint32_t lastUs = 0;
    const uint32_t nowUs = micros();
    float dt = (nowUs - lastUs) / 1000000.0f; //real time since last step, loop can run late so it is not always 10 ms
    lastUs = nowUs;
    if (dt <= 0.0f || dt > 0.1f) { //first step or a long stall so use the normal 10 ms
        dt = CONTROL_PERIOD_MS / 1000.0f;
    }
    const uint32_t now = millis();

    float rate;
    if (imuOk && mpu_read_gyro_z(rate)) {
        heading_rad += (rate - gyroBias_rad_s) * dt; //integrate, angle += turn rate * time step
    }

    bool armed = (now - bootMs) > (uint32_t)ESC_ARM_MS;

    //mode, AUTO only while radio switch says so and radio alive
    bool modeFresh = rx_fresh(rxMode, now);
    bool wantAuto = modeFresh && rx_us(rxMode) > RX_AUTO_US;
#if !REQUIRE_RC_FOR_AUTO
    if (!modeFresh) {
        wantAuto = true;
    }
#endif
#if IGNORE_RC_MODE
    wantAuto = true;
#endif
    if (wantAuto != autoMode) {
        autoMode = wantAuto;
        burstStart = now;
    }
    if (!autoMode && state != IDLE) { //driver took over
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

    //throttle
    int dir, escOut;
    if (autoMode) {
        dir = apply_reverse_rule(burst_direction(now, wantedSpeed), now);
        escOut = ESC_NEUTRAL_US;
        if (dir > 0) {
            escOut = escFwdUs;
        } else if (dir < 0) {
            escOut = escRevUs;
        }
    } else { //MANUAL, copy stick, neutral if radio lost or ESC not armed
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

    //virtual distance and speed, manual counts too
    float target = 0.0f;
    if (dir > 0) {
        target = V_RUN_FWD_MPS;
    } else if (dir < 0) {
        target = -V_RUN_REV_MPS;
    }
    speedEst += (target - speedEst) * (dt / SPEED_TAU_S); //first order lag, speed moves toward target a share each step, SPEED_TAU_S is how slow
    dist_m += speedEst * dt * distScale; //distScale from calibration

    //steering
    if (autoMode) {
        float delta = constrain(wantedWheelDeg, -DELTA_USE_DEG, DELTA_USE_DEG);
        float step = STEER_SLEW_DEG_S * dt;
        wheelDeg += constrain(delta - wheelDeg, -step, step); //slew limit, wheels move at most step per control step so servo does not jump
        pulse_us(PIN_STEER, CH_STEER, steerCenterUs + (int)(STEER_SIGN * wheelDeg / DELTA_FULL_DEG * STEER_LOCK_US));
    } else { //MANUAL, copy stick, centre if radio lost
        int us = steerCenterUs;
        if (rx_fresh(rxSteer, now)) {
            us = constrain(rx_us(rxSteer), steerCenterUs - STEER_LOCK_US - 100, steerCenterUs + STEER_LOCK_US + 100);
        }
        pulse_us(PIN_STEER, CH_STEER, us);
        wheelDeg = (us - steerCenterUs) * DELTA_FULL_DEG / (STEER_SIGN * STEER_LOCK_US); //so AUTO starts from here
    }
}

void setup() {
    Serial.begin(115200);
    bootMs = millis();
    PWM_ATTACH(PIN_ESC, CH_ESC, 50, 14);
    PWM_ATTACH(PIN_STEER, CH_STEER, 50, 14);
    PWM_ATTACH(PIN_GATE, CH_GATE, 50, 14);
    pulse_us(PIN_ESC, CH_ESC, ESC_NEUTRAL_US); //neutral first
    pulse_us(PIN_STEER, CH_STEER, steerCenterUs);
    gate_us(GATE_CLOSED_US);

    pinMode(PIN_RX_STEER, INPUT);
    pinMode(PIN_RX_THR, INPUT);
    pinMode(PIN_RX_MODE, INPUT);
    attachInterrupt(digitalPinToInterrupt(PIN_RX_STEER), isr_rx_steer, CHANGE); //CHANGE means run the function on both rising and falling edge
    attachInterrupt(digitalPinToInterrupt(PIN_RX_THR), isr_rx_throttle, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_RX_MODE), isr_rx_mode, CHANGE);
    imuOk = mpu_init();
}

void loop() {
    static uint32_t nextControl = 0; //static keeps its value between loop() calls

    //read Pi commands, one line at a time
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
    if ((int32_t)(now - nextControl) >= 0) { //runs every CONTROL_PERIOD_MS without delay(), serial keeps being read in between
        nextControl = now + CONTROL_PERIOD_MS;
        control_step();
    }
}
