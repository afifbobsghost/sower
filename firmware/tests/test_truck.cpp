/* Runs sower_truck.ino on PC against imperfect pretend truck, checks stops at right spots */
//usage, g++ -std=c++17 -O1 -Imock test_truck.cpp -o test_truck && ./test_truck [speedError centreDeg lockScale]
#include <cstdio>
#include <string>
#include <vector>
#include "Arduino.h"
#include "Wire.h"

uint32_t mockMs = 0;
int mockPulseUs[40] = {0};
SerialMock Serial;
double mockGyroRaw = 0;
WireMock Wire;

#include "../sower_truck/sower_truck.ino"

//pretend truck
double truckX = 0, truckY = 0, truckHeading = 0, truckSpeed = 0; //metres, radians
double fwdSpeed = 0.300, revSpeed = 0.335; //set in main from speed error
double centreDeg = 0.3, lockScale = 0.98; //steering centre error, share of lock that happens
const double TAU = 0.10, BIAS_DEG_S = 0.8;

//one ms of pretend truck
void plant_step() {
    const double dt = 0.001;
    int escPulse = mockPulseUs[PIN_ESC];
    double target = 0.0;
    if (escPulse >= 1550) {
        target = fwdSpeed;
    } else if (escPulse <= 1450) {
        target = -revSpeed;
    }
    truckSpeed += (target - truckSpeed) * dt / TAU;

    double delta = ((mockPulseUs[PIN_STEER] - 1500) / 400.0 * 25.0 * lockScale + centreDeg) * M_PI / 180.0;
    truckHeading += truckSpeed * tan(delta) / 0.186 * dt;
    truckX += truckSpeed * cos(truckHeading) * dt;
    truckY += truckSpeed * sin(truckHeading) * dt;

    double yawDegPerS = truckSpeed * tan(delta) / 0.186 * 180.0 / M_PI;
    mockGyroRaw = -(yawDegPerS + BIAS_DEG_S) * 65.5; //firmware multiplies this by GYRO_Z_SIGN which is -1
}

void run_ms(int milliseconds) {
    for (int i = 0; i < milliseconds; i++) {
        mockMs++;
        plant_step();
        loop();
    }
}

//send command, run until line comes back
std::string ask(const std::string& command, int maxMs) {
    Serial.out.clear();
    Serial.in = command + "\n";
    for (int i = 0; i < maxMs && Serial.out.find('\n') == std::string::npos; i++) {
        run_ms(1);
    }
    return Serial.out.substr(0, Serial.out.find('\n'));
}

int main(int argc, char** argv) {
    double speedError = argc > 1 ? atof(argv[1]) : 0.03; //0.03 means 3% slower than V_RUN
    fwdSpeed = V_RUN_FWD_MPS * (1 - speedError);
    revSpeed = V_RUN_REV_MPS * (1 - speedError);
    if (argc > 2) {
        centreDeg = atof(argv[2]);
    }
    if (argc > 3) {
        lockScale = atof(argv[3]);
    }
    printf("speed error %.0f%%, steering centre error %.1f deg, lock %.0f%%\n", speedError * 100, centreDeg, lockScale * 100);

    setup();
    run_ms(3000); //ESC arming time
    printf("%s\n", ask("HELLO", 100).c_str());

    int failures = 0;
    const int routeCols = 7, routeRows = 4;
    const double spacing = 0.06, rowSpacing = 0.06;
    printf("%s\n", ask("START 7 4 60 60", 100).c_str());
    std::string reply = ask("NEXT", 5000); //first NEXT stays on spot 0
    printf("spot 0: %s\n", reply.c_str());

    double worstPosition = 0, worstHeading = 0;
    for (int n = 1; n < routeCols * routeRows; n++) {
        reply = ask("NEXT", 90000);

        int row = n / routeCols;
        int along = n % routeCols;
        double wantX = (row % 2 == 0) ? along * spacing : (routeCols - 1 - along) * spacing;
        double wantY = row * rowSpacing;
        double error = hypot(truckX - wantX, truckY - wantY);
        double headingError = fabs(truckHeading) * 180 / M_PI;
        if (error > worstPosition) {
            worstPosition = error;
        }
        if (headingError > worstHeading) {
            worstHeading = headingError;
        }

        if (n % 7 == 0 || n == 1) {
            printf("spot %2d: %-10s at (%.3f, %.3f) want (%.3f, %.3f) error %.1f mm, heading %.1f deg\n", n, reply.c_str(), truckX, truckY, wantX, wantY, error * 1000, headingError);
        }
        if (reply != "ARRIVED " + std::to_string(n)) {
            printf("  FAIL: unexpected reply\n");
            failures++;
            break;
        }
    }

    std::string last = ask("NEXT", 100);
    printf("after the last spot: %s\n", last.c_str());
    if (last != "END") {
        failures++;
    }
    printf("DROP -> %s\n", ask("DROP", 1000).c_str());
    printf("worst position error %.1f mm, worst heading error %.1f deg\n", worstPosition * 1000, worstHeading);
    if (worstPosition > 0.030 || worstHeading > 5.0) {
        printf("FAIL: too far off\n");
        failures++;
    }

    if (failures > 0) {
        printf("FAILED\n");
        return 1;
    }
    printf("PASSED\n");
    return 0;
}
