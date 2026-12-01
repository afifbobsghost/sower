/* Runs Pi program on simulator for random fields, prints score. This code was inspired by the MTE301 Lab repository, https://github.com/TakShimoda/MTE301_Lab. Citations are made in the report */
//usage, build/run_sim --settings settings.txt --seeds 12 13 14 [--render folder]
//--render folder, writes field_<seed>.png, truth_<seed>.csv, map_<seed>.csv
//--window [speed], watch in two windows, p pauses, arrows step
//--snapshot prefix and --spot N saves the windows after spot N, the last spot if not given
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
#include "sower/classifier.hpp"
#include "sower/field_sim.hpp"
#include "sower/mission.hpp"
#include "sower/settings.hpp"
#ifdef SOWER_HAS_SFML
#include "sower/window.hpp"
#endif

using namespace std;

int main(int argc, char** argv) {
    string settingsPath = "settings.txt";
    string renderFolder, snapshot;
    int windowSpeed = 0, snapshotSpot = 0;
    vector<unsigned> seeds;

    //command line
    for (int i = 1; i < argc; i++) {
        string arg = argv[i];
        if (arg == "--settings" && i + 1 < argc) {
            settingsPath = argv[++i];
        } else if (arg == "--render" && i + 1 < argc) {
            renderFolder = argv[++i];
        } else if (arg == "--snapshot" && i + 1 < argc) {
            snapshot = argv[++i];
        } else if (arg == "--spot" && i + 1 < argc) {
            snapshotSpot = atoi(argv[++i]);
        } else if (arg == "--window") {
            windowSpeed = 1;
            if (i + 1 < argc && isdigit(argv[i + 1][0])) {
                windowSpeed = atoi(argv[++i]);
            }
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
        Trace trace; //what model saw, for window
        RecordingRobot recorder(robot, classifier, trace);
        SpotMap map = run_mission(recorder, classifier, settings);
        Score score = score_map(field, map);

        cout << "field " << seeds[i] << ": " << score.badSpots << " bad spots of " << score.spots << ", planted " << score.planted
             << ", on bad ground " << score.plantedOnBad << ", good spots called bad " << score.goodCalledBad << ", map correct "
             << 100 * score.correct / score.spots << "%\n";

        if (!renderFolder.empty()) {
            render_result(field, map, settings, renderFolder + "/field_" + to_string(seeds[i]) + ".png");
            field.write_csv(renderFolder + "/truth_" + to_string(seeds[i]) + ".csv");
            map.save_csv(renderFolder + "/map_" + to_string(seeds[i]) + ".csv");
        }

#ifdef SOWER_HAS_SFML
        if (windowSpeed > 0) {
            show_window(field, map, trace, settings, windowSpeed, "", 0);
        }
        if (!snapshot.empty()) {
            show_window(field, map, trace, settings, 1, snapshot + "_" + to_string(seeds[i]), snapshotSpot);
        }
#endif
#ifndef SOWER_HAS_SFML
        if (windowSpeed > 0 || !snapshot.empty()) {
            cerr << "no window, built without SFML, run sudo apt install libsfml-dev then rebuild" << endl; //was silent before
        }
#endif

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

    if (total.plantedOnBad == 0) { //0 only if no seed on bad ground
        return 0;
    }
    return 1;
}
