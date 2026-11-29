/* The simulator tests if the model can tell good ground from bad ground in a picture. This code was inspired by the MTE301 Lab repository, https://github.com/TakShimoda/MTE301_Lab. Citations are made in the report */
#pragma once
#include <random>
#include <string>
#include <vector>
#include <opencv2/core.hpp>
#include "sower/classifier.hpp"
#include "sower/robot.hpp"
#include "sower/settings.hpp"
#include "sower/spot_map.hpp"


//rectangle in the field, in cells
struct Object {
    int x, y; //top left cell
    int width, height; //size in cells
};


//true ground, 0 is good and 1 is an object like rock or debris or burnt patch
class Field {
private:
    bool is_occupied(const Object& o) const; //anything within occupancyTol_m of object
    void occupy_grid(const Object& o); //write object into grid
    Settings s;
    int numRows, numCols;
    std::vector<int> cells;

public:
    Field(const Settings& settings, unsigned seed);
    void spot_xy(int row, int col, double& x, double& y) const; //spot position in metres
    bool spot_is_bad(int row, int col) const; //object under gate at this spot
    void write_csv(const std::string& path) const; //the grid
    int rows() const { return numRows; }
    int cols() const { return numCols; }
    int cell(int r, int c) const { return cells[r * numCols + c]; }
};


//robot in simulator, moves perfectly, look gives photo of good or bad ground from truth
//same spot again gives same photo plus noise
class SimRobot : public Robot {
private:
    Settings s;
    const Field& field; //reference to the real Field, no copy
    const std::vector<cv::Mat>& good;
    const std::vector<cv::Mat>& bad;
    std::mt19937 random; //random number for photo
    cv::RNG noiseRandom; //random number for noise
    cv::Mat photo; //photo of where truck is
    int shownVisit = 0; //spot the photo belongs to
    int visit = 0; //spot number

public:
    SimRobot(const Settings& settings, const Field& field, const std::vector<cv::Mat>& goodPhotos,
             const std::vector<cv::Mat>& badPhotos, unsigned seed);
    bool next_spot() override; //override, replaces Robot's version, compiler checks name and types match
    cv::Mat look() override; //return photo for current spot
    void drop() override {} //record dropping seed in map
};


//what model saw and said at each spot, for the window
struct Look {
    cv::Mat photo;
    double pGood;
};

struct Trace {
    std::vector<std::vector<Look>> visits; //visits[v] all photos taken at v-th spot
};


//wraps SimRobot, records photos and p_good into visits
//wraps another Robot, passes every call through and also records it
//lets the window show what the model saw without changing SimRobot
class RecordingRobot : public Robot {
private:
    Robot& inner;
    const Classifier& model;
    Trace& record;

public:
    RecordingRobot(Robot& innerRobot, const Classifier& classifier, Trace& trace);
    bool next_spot() override;
    cv::Mat look() override;
    void drop() override { inner.drop(); }
    void stop() override { inner.stop(); }
};


std::vector<cv::Mat> load_photos(const std::string& folder); //loads photos from folder


//how well map matches truth
struct Score {
    int spots = 0, goodSpots = 0, badSpots = 0;
    int planted = 0;
    int plantedOnBad = 0; //seeds dropped on bad ground, the worst mistake
    int badCalledGood = 0; //bad spots called good
    int goodCalledBad = 0; //good spots called bad, these are lost planting spots
    int correct = 0; //map and truth agree
};

Score score_map(const Field& field, const SpotMap& map); //compares SpotMap with Field


void render_result(const Field& field, const SpotMap& map, const Settings& settings, const std::string& pngPath); //draws picture of field and map
