#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
#include "sower/classifier.hpp"
#include "sower/field_sim.hpp"
#include "sower/mission.hpp"
#include "sower/settings.hpp"

using namespace std;

int main(int argc, char** argv) {
    string settingsPath = "settings.txt";
    string renderFolder;
    vector<unsigned> seeds;

    for (int i = 1; i < argc; i++) {
        string arg = argv[i];
        if (arg == "--settings" && i + 1 < argc) {
            settingsPath = argv[++i];
        } else if (arg == "--render" && i + 1 < argc) {
            renderFolder = argv[++i];
        } else if (arg == "--seeds") {
            while (i + 1 < argc && argv[i + 1][0] != '-') {
                seeds.push_back(atoi(argv[++i]));
            }
        }
    }
    if (seeds.empty()) {
        seeds.push_back(12);
    }

    Settings settings = load_settings(settingsPath);
    Classifier classifier(settings.model, settings.goodConfidence);
    vector<cv::Mat> good = load_photos(settings.photos + "/good");
    vector<cv::Mat> bad = load_photos(settings.photos + "/bad");

    Score total;
    for (size_t i = 0; i < seeds.size(); i++) {
        Field field(settings, seeds[i]);
        SimRobot robot(settings, field, good, bad, seeds[i]);
        SpotMap map = run_mission(robot, classifier, settings);
        Score score = score_map(field, map);

        cout << "field " << seeds[i] << ": " << score.badSpots << " bad spots of " << score.spots << ", planted " << score.planted
             << ", on bad ground " << score.plantedOnBad << ", good spots called bad " << score.goodCalledBad << ", map correct "
             << 100 * score.correct / score.spots << "%\n";

        if (!renderFolder.empty()) {
            render_result(field, map, settings, renderFolder + "/field_" + to_string(seeds[i]) + ".png");
            field.write_csv(renderFolder + "/truth_" + to_string(seeds[i]) + ".csv");
            map.save_csv(renderFolder + "/map_" + to_string(seeds[i]) + ".csv");
        }

        total.spots += score.spots;
        total.goodSpots += score.goodSpots;
        total.badSpots += score.badSpots;
        total.planted += score.planted;
        total.plantedOnBad += score.plantedOnBad;
        total.badCalledGood += score.badCalledGood;
        total.goodCalledBad += score.goodCalledBad;
        total.correct += score.correct;
    }

    cout << "total: " << total.spots << " spots (" << total.badSpots << " bad), planted " << total.planted << ", on bad ground "
         << total.plantedOnBad << ", bad spots called good " << total.badCalledGood << ", good spots called bad "
         << total.goodCalledBad << ", map correct " << 100.0 * total.correct / total.spots << "%\n";

    if (total.plantedOnBad == 0) {
        return 0;
    }
    return 1;
}
