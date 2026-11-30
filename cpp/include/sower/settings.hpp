/* All numbers the Pi program needs, from settings.txt */
#pragma once
#include <string>


struct Settings {
    //route
    int cols = 7; //number of spots per row
    int rows = 4; //number of rows
    double firstSpot_x_m = 0.06, firstSpot_y_m = 0.06; //where the first spot is based off of the field's corner
    double spacing_m = 0.06; //distance between spots along a row
    double rowSpacing_m = 0.06; //distance between rows
    double fieldW_m = 0.5, fieldH_m = 0.3; //size of the planting area
    int hopper = 20; //how many seeds the truck is carrying

    //model
    std::string model = "models/forest.txt";
    double goodConfidence = 0.7; //plant only if model is this confident
    int photosPerSpot = 1; //photos taken at every spot, the p_good value is averaged
    double unsureLow = 0.4; //if the average is between this and the confidence value spot is doubtful
    int extraPhotos = 3; //this many extra photos are taken if spot is doubtful

    //truck
    std::string serialPort = "/dev/ttyACM0";
    std::string camera = "0"; //webcam number, or the name of a picture file
    int escFwdUs = 0, escRevUs = 0; //motor pulse widths, 0 keeps what the truck has
    int burstOnMs = 0, burstPeriodMs = 0; //length of one push and of push plus rest, 0 keeps what the truck has
    double cruiseMps = 0; //speed between spots, 0 keeps what the truck has
    double distScale = 0; //real distance / the truck's own distance, 0 keeps what the truck has
    int steerCenterUs = 0; //steering pulse for wheels straight, 0 keeps what the truck has

    //simulator
    std::string photos = "photos/test";
    double cameraNoise = 4; //grey-level noise is added to every repeated look at the same spot
    double cell_m = 0.005; //size of one cell
    double lookHalf_m = 0.0255; //judges the ground within this distance of the dropper
    int numObjects = 8; //how many rocks, debris, burnt patches are placed in the field
    double minObjSize_m = 0.03, maxObjSize_m = 0.06; //the smallest and largest sizes of an object
    double occupancyTol_m = 0.03; //at least this much distance between objects
};


Settings load_settings(const std::string& path); //reads the file and stops with an error message if a line is not understood
