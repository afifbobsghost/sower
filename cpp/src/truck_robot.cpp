/* Drives real truck with text commands and camera */
#include "sower/truck_robot.hpp"
#include <stdexcept>

using namespace std;
using namespace cv;

TruckRobot::TruckRobot(const Settings& settings, SerialPort& serialPort, Camera& cam)
    : port(serialPort), camera(cam), s(settings) { //initializer list, port and camera are references to the same objects as in main
    string reply = ask("HELLO", 4000);
    if (reply.rfind("HELLO sower_truck", 0) != 0) { //rfind(text, 0) == 0 means the reply starts with text
        throw runtime_error("the truck did not answer HELLO (got: " + reply + ")");
    }

    //settings for the truck's motor, only the ones that are not 0
    const pair<string, double> tuning[] = {{"FWD", s.escFwdUs}, {"REV", s.escRevUs}, {"ON", s.burstOnMs}, {"PERIOD", s.burstPeriodMs},
                                           {"CRUISE", s.cruiseMps}, {"SCALE", s.distScale}, {"CENTER", s.steerCenterUs}};
    for (const auto& setting : tuning) {
        if (setting.second != 0) {
            reply = ask("SET " + setting.first + " " + to_string(setting.second), 2000);
            if (reply != "OK") {
                throw runtime_error("the truck refused SET " + setting.first + ": " + reply);
            }
        }
    }

    int spacing_mm = int(s.spacing_m * 1000 + 0.5); //+0.5 rounds to nearest, truck uses whole mm
    int rowSpacing_mm = int(s.rowSpacing_m * 1000 + 0.5);
    reply = ask("START " + to_string(s.cols) + " " + to_string(s.rows) + " " + to_string(spacing_mm) + " " + to_string(rowSpacing_mm), 4000);
    if (reply != "OK") {
        throw runtime_error("the truck refused START: " + reply);
    }
}

string TruckRobot::ask(const string& command, int timeoutMs) {
    port.send_line(command);

    string line;
    while (port.read_line(line, timeoutMs)) {
        if (line.rfind("ABORT", 0) == 0) {
            throw runtime_error("the truck stopped: " + line);
        }
        if (line.rfind("ERR", 0) == 0) {
            throw runtime_error("the truck said: " + line);
        }
        return line;
    }
    throw runtime_error("no answer from the truck to " + command);
}

bool TruckRobot::next_spot() {
    string reply = ask("NEXT", 120000); //row change takes a while
    return reply.rfind("ARRIVED", 0) == 0; //anything else like END means done
}

Mat TruckRobot::look() {
    return camera.grab();
}

void TruckRobot::drop() {
    string reply = ask("DROP", 5000);
    if (reply != "DROPPED") {
        throw runtime_error("unexpected answer to DROP: " + reply);
    }
}

void TruckRobot::stop() {
    try {
        ask("STOP", 2000);
    } catch (const exception&) {
        //nothing to do, the truck stops by itself anyway
    }
}
