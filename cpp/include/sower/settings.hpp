#pragma once
#include <string>

struct Settings {
    int cols = 7;
    int rows = 4;
    double firstSpot_x_m = 0.06, firstSpot_y_m = 0.06;
    double spacing_m = 0.06;
    double rowSpacing_m = 0.06;
    double fieldW_m = 0.5, fieldH_m = 0.3;
    int hopper = 20;

    std::string model = "models/forest.txt";
    double goodConfidence = 0.7;
    int photosPerSpot = 1;
    double unsureLow = 0.4;
    int extraPhotos = 3;

    std::string serialPort = "/dev/ttyACM0";
    std::string camera = "0";

    std::string photos = "photos/test";
    double cameraNoise = 4;
    double cell_m = 0.005;
    double lookHalf_m = 0.0255;
    int numObjects = 8;
    double minObjSize_m = 0.03, maxObjSize_m = 0.06;
    double occupancyTol_m = 0.03;
};

Settings load_settings(const std::string& path);
