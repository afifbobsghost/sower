#include "sower/mission.hpp"
#include <iostream>

using namespace std;

static double average_p_good(Robot& robot, const Classifier& classifier, int photos) {
    double sum = 0;
    for (int i = 0; i < photos; i++) {
        sum += classifier.p_good(robot.look());
    }
    return sum / photos;
}

SpotMap run_mission(Robot& robot, const Classifier& classifier, const Settings& settings) {
    SpotMap map(settings.rows, settings.cols);
    int seedsLeft = settings.hopper;
    int visit = 0;

    while (robot.next_spot()) {
        int row, col;
        SpotMap::spot_of_visit(visit, settings.cols, row, col);
        visit++;

        double pGood = average_p_good(robot, classifier, settings.photosPerSpot);

        bool doubtful = pGood >= settings.unsureLow && pGood < settings.goodConfidence;
        if (doubtful && settings.extraPhotos > 0) {
            double pMore = average_p_good(robot, classifier, settings.extraPhotos);
            pGood = (pGood * settings.photosPerSpot + pMore * settings.extraPhotos) / (settings.photosPerSpot + settings.extraPhotos);
        }

        cout << "spot " << row << " " << col << " p_good " << pGood << endl;
        if (pGood < settings.goodConfidence) {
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
