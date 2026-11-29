/* Pi in the real truck, picture at each stop, decide, drop seed on good ground */
//usage, build/run_truck --settings settings.txt [--camera 0 or picture.jpg] [--port /dev/ttyACM0] [--out map.csv]
#include <iostream>
#include <string>
#include "sower/camera.hpp"
#include "sower/classifier.hpp"
#include "sower/mission.hpp"
#include "sower/serial_port.hpp"
#include "sower/settings.hpp"
#include "sower/truck_robot.hpp"

using namespace std;

int main(int argc, char** argv) {
    string settingsPath = "settings.txt", out = "map.csv";
    string cameraArg, portArg;

    for (int i = 1; i + 1 < argc; i += 2) {
        string arg = argv[i];
        if (arg == "--settings") {
            settingsPath = argv[i + 1];
        } else if (arg == "--camera") {
            cameraArg = argv[i + 1];
        } else if (arg == "--port") {
            portArg = argv[i + 1];
        } else if (arg == "--out") {
            out = argv[i + 1];
        }
    }

    try {
        Settings settings = load_settings(settingsPath);
        Classifier classifier(settings.model, settings.goodConfidence);
        Camera camera(cameraArg.empty() ? settings.camera : cameraArg);
        SerialPort port(portArg.empty() ? settings.serialPort : portArg);
        TruckRobot robot(settings, port, camera);

        SpotMap map = run_mission(robot, classifier, settings);
        robot.stop();
        map.print();
        map.save_csv(out);
        cout << "map saved to " << out << "\n";
    } catch (const exception& e) {
        cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
