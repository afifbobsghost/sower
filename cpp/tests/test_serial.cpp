#include <pty.h>
#include <unistd.h>
#include <iostream>
#include <string>
#include <filesystem>
#include <thread>
#include "sower/classifier.hpp"
#include "sower/mission.hpp"
#include "sower/serial_port.hpp"
#include "sower/truck_robot.hpp"

using namespace std;

int masterFd;

void reply(const string& text) {
    string line = text + "\n";
    if (write(masterFd, line.c_str(), line.size()) < 0) {
        cerr << "write failed\n";
    }
}

void fake_truck(int cols, int rows, int* drops) {
    string buffer;
    int spot = 0;
    bool first = true;

    while (true) {
        char c;
        if (read(masterFd, &c, 1) != 1) {
            return;
        }
        if (c != '\n') {
            buffer += c;
            continue;
        }

        string command = buffer;
        buffer.clear();

        if (command == "HELLO") {
            reply("HELLO sower_truck 3");
        } else if (command.rfind("START", 0) == 0) {
            reply("OK");
        } else if (command == "NEXT") {
            if (first) {
                first = false;
                reply("ARRIVED 0");
            } else if (spot + 1 >= cols * rows) {
                reply("END");
            } else {
                spot++;
                reply("ARRIVED " + to_string(spot));
            }
        } else if (command == "DROP") {
            (*drops)++;
            reply("DROPPED");
        } else if (command == "STOP") {
            reply("OK");
            return;
        }
    }
}

int main() {
    int slaveFd;
    char name[64];
    openpty(&masterFd, &slaveFd, name, nullptr, nullptr);

    Settings settings = load_settings("settings.txt");
    settings.cols = 3;
    settings.rows = 2;
    int drops = 0;
    thread truck(fake_truck, settings.cols, settings.rows, &drops);

    SerialPort port(name);
    string goodPicture = filesystem::directory_iterator("photos/test/good")->path().string();
    Camera camera(goodPicture);
    TruckRobot robot(settings, port, camera);
    Classifier classifier(settings.model, settings.goodConfidence);
    SpotMap map = run_mission(robot, classifier, settings);
    truck.join();

    bool ok = map.count(PLANTED) == 6 && drops == 6 && map.count(UNSEEN) == 0;
    cout << "planted " << map.count(PLANTED) << " of 6, DROP commands received " << drops << "\n";
    if (!ok) {
        cout << "FAILED\n";
        return 1;
    }
    cout << "PASSED\n";
    return 0;
}
