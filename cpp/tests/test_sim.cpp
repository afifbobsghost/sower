/* Whole Pi program on simulator, almost no seeds on bad ground. This code was inspired by the MTE301 Lab repository, https://github.com/TakShimoda/MTE301_Lab. Citations are made in the report */
#include <iostream>
#include "sower/classifier.hpp"
#include "sower/field_sim.hpp"
#include "sower/mission.hpp"

using namespace std;

int main() {
    Settings settings = load_settings("settings.txt");
    settings.cols = 7; //test always uses the 7x4 grid, so the recorded numbers stay valid when settings.txt has the 3 row real run
    settings.rows = 4;
    settings.fieldW_m = 0.5; //and the same field size
    settings.fieldH_m = 0.3;
    Classifier classifier(settings.model, settings.goodConfidence);
    vector<cv::Mat> good = load_photos(settings.photos + "/good");
    vector<cv::Mat> bad = load_photos(settings.photos + "/bad");

    int spots = 0, badSpots = 0, planted = 0, onBad = 0, lost = 0, correct = 0;
    for (unsigned seed = 1; seed <= 20; seed++) {
        Field field(settings, seed);
        SimRobot robot(settings, field, good, bad, seed);
        Score s = score_map(field, run_mission(robot, classifier, settings));

        spots += s.spots;
        badSpots += s.badSpots;
        planted += s.planted;
        onBad += s.plantedOnBad;
        lost += s.goodCalledBad;
        correct += s.correct;
    }

    double badRate = 0;
    if (badSpots > 0) {
        badRate = 100.0 * onBad / badSpots;
    }
    cout << spots << " spots (" << badSpots << " bad): seeds on bad ground " << onBad << " (" << badRate << "% of bad spots), good spots lost "
         << lost << ", map correct " << 100.0 * correct / spots << "%\n";

    bool ok = badRate < 3.0 && correct > 0.95 * spots && planted > 0;
    if (!ok) {
        cout << "FAILED\n";
        return 1;
    }
    cout << "PASSED\n";
    return 0;
}
