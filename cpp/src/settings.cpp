/* Reads settings.txt, name and value per line, # is comment */
#include "sower/settings.hpp"
#include <fstream>
#include <stdexcept>

using namespace std;

//cuts the spaces, tabs and line endings off both ends of a word
static string trim(const string& text) {
    size_t first = text.find_first_not_of(" \t\r\n");
    if (first == string::npos) {
        return "";
    }
    size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

Settings load_settings(const string& path) {
    ifstream file(path);
    if (!file) {
        throw runtime_error("Cannot open settings file " + path);
    }

    Settings s;
    string line;

    while (getline(file, line)) {
        int hashtag = line.find("#");
        if (hashtag >= 0) {
            line = line.substr(0, hashtag); //removing comments from input
        }

        line = trim(line);
        size_t spacePos = line.find_first_of(" \t"); //find where the space is

        if (spacePos == string::npos) { //no space means line has 1 word or no words
            continue;
        }

        string name = line.substr(0, spacePos);
        string value = trim(line.substr(spacePos + 1));

        //route
        if (name == "cols") {
            s.cols = stoi(value);
        } else if (name == "rows") {
            s.rows = stoi(value);
        } else if (name == "firstSpot_x_m") {
            s.firstSpot_x_m = stod(value);
        } else if (name == "firstSpot_y_m") {
            s.firstSpot_y_m = stod(value);
        } else if (name == "spacing_m") {
            s.spacing_m = stod(value);
        } else if (name == "rowSpacing_m") {
            s.rowSpacing_m = stod(value);
        } else if (name == "fieldW_m") {
            s.fieldW_m = stod(value);
        } else if (name == "fieldH_m") {
            s.fieldH_m = stod(value);
        } else if (name == "hopper") {
            s.hopper = stoi(value);
        }

        //model
        else if (name == "model") {
            s.model = value;
        } else if (name == "goodConfidence") {
            s.goodConfidence = stod(value);
        } else if (name == "photosPerSpot") {
            s.photosPerSpot = stoi(value);
        } else if (name == "unsureLow") {
            s.unsureLow = stod(value);
        } else if (name == "extraPhotos") {
            s.extraPhotos = stoi(value);
        }

        //truck
        else if (name == "serialPort") {
            s.serialPort = value;
        } else if (name == "camera") {
            s.camera = value;
        } else if (name == "escFwdUs") {
            s.escFwdUs = stoi(value);
        } else if (name == "escRevUs") {
            s.escRevUs = stoi(value);
        } else if (name == "burstOnMs") {
            s.burstOnMs = stoi(value);
        } else if (name == "burstPeriodMs") {
            s.burstPeriodMs = stoi(value);
        } else if (name == "cruiseMps") {
            s.cruiseMps = stod(value);
        } else if (name == "distScale") {
            s.distScale = stod(value);
        } else if (name == "steerCenterUs") {
            s.steerCenterUs = stoi(value);
        }

        //simulator
        else if (name == "photos") {
            s.photos = value;
        } else if (name == "cameraNoise") {
            s.cameraNoise = stod(value);
        } else if (name == "cell_m") {
            s.cell_m = stod(value);
        } else if (name == "lookHalf_m") {
            s.lookHalf_m = stod(value);
        } else if (name == "numObjects") {
            s.numObjects = stoi(value);
        } else if (name == "minObjSize_m") {
            s.minObjSize_m = stod(value);
        } else if (name == "maxObjSize_m") {
            s.maxObjSize_m = stod(value);
        } else if (name == "occupancyTol_m") {
            s.occupancyTol_m = stod(value);
        }

        //error handling
        else {
            throw runtime_error("unknown setting '" + name + "' in " + path);
        }
    }

    return s;
}
