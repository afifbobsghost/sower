/* Runs mission, per spot look, decide, plant, fill map */
#include "sower/mission.hpp"

using namespace std;

//average p_good over photos so one noisy photo cannot decide
static double average_p_good(Robot& robot, const Classifier& classifier, int photos) {
    double sum = 0;
    for (int i = 0; i < photos; i++) {
        sum += classifier.p_good(robot.look()); //look takes a new photo each time, camera noise makes them differ a little
    }
    return sum / photos;
}

SpotMap run_mission(Robot& robot, const Classifier& classifier, const Settings& settings) {
    SpotMap map(settings.rows, settings.cols);
    int seedsLeft = settings.hopper;
    int visit = 0;

    while (robot.next_spot()) {
        int row, col;
        SpotMap::spot_of_visit(visit, settings.cols, row, col); //row and col are filled in by the function, they are passed by reference
        visit++;

        double pGood = average_p_good(robot, classifier, settings.photosPerSpot);

        bool doubtful = pGood >= settings.unsureLow && pGood < settings.goodConfidence; //between unsureLow and goodConfidence, not sure either way
        if (doubtful && settings.extraPhotos > 0) { //unsure, look again and average all
            double pMore = average_p_good(robot, classifier, settings.extraPhotos);
            pGood = (pGood * settings.photosPerSpot + pMore * settings.extraPhotos) / (settings.photosPerSpot + settings.extraPhotos); //weighted average, first photos count photosPerSpot times and extra ones extraPhotos times
        }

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
