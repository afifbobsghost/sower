#include "sower/mission.hpp"
#include <iostream>

using namespace std;

SpotMap run_mission(Robot& robot, const Classifier& classifier, const Settings& settings) {
    SpotMap map(settings.rows, settings.cols);
    int seedsLeft = settings.hopper;
    int visit = 0;

    while (robot.next_spot()) {
        int row, col;
        SpotMap::spot_of_visit(visit, settings.cols, row, col);
        visit++;

        Verdict v = classifier.judge(robot.look());
        cout << "spot " << row << " " << col << " p_good " << v.pGood << endl;

        if (!v.good) {
            map.set(row, col, BAD);
        } else if (seedsLeft > 0) {
            robot.drop();
            seedsLeft--;
            map.set(row, col, PLANTED);
        } else {
            map.set(row, col, GOOD);
        }
    }

    robot.stop();
    return map;
}
