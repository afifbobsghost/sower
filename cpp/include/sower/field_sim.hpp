#pragma once
#include <random>
#include <string>
#include <vector>
#include <opencv2/core.hpp>
#include "sower/classifier.hpp"
#include "sower/robot.hpp"
#include "sower/settings.hpp"
#include "sower/spot_map.hpp"

struct Object {
    int x, y;
    int width, height;
};

class Field {
public:
    Field(const Settings& settings, unsigned seed);

    void spot_xy(int row, int col, double& x, double& y) const;
    bool spot_is_bad(int row, int col) const;
    void write_csv(const std::string& path) const;
    int rows() const { return numRows; }
    int cols() const { return numCols; }
    int cell(int r, int c) const { return cells[r * numCols + c]; }

private:
    bool is_occupied(const Object& o) const;
    void occupy_grid(const Object& o);
    Settings s;
    int numRows, numCols;
    std::vector<int> cells;
};

class SimRobot : public Robot {
public:
    SimRobot(const Settings& settings, const Field& field, const std::vector<cv::Mat>& goodPhotos,
             const std::vector<cv::Mat>& badPhotos, unsigned seed);
    bool next_spot() override;
    cv::Mat look() override;
    void drop() override {}

private:
    Settings s;
    const Field& field;
    const std::vector<cv::Mat>& good;
    const std::vector<cv::Mat>& bad;
    std::mt19937 random;
    cv::RNG noiseRandom;
    cv::Mat photo;
    int shownVisit = 0;
    int visit = 0;
};

struct Look {
    cv::Mat photo;
    double pGood;
};

struct Trace {
    std::vector<std::vector<Look>> visits;
};

class RecordingRobot : public Robot {
public:
    RecordingRobot(Robot& innerRobot, const Classifier& classifier, Trace& trace);
    bool next_spot() override;
    cv::Mat look() override;
    void drop() override { inner.drop(); }
    void stop() override { inner.stop(); }

private:
    Robot& inner;
    const Classifier& model;
    Trace& record;
};

std::vector<cv::Mat> load_photos(const std::string& folder);

struct Score {
    int spots = 0, goodSpots = 0, badSpots = 0;
    int planted = 0;
    int plantedOnBad = 0;
    int badCalledGood = 0;
    int goodCalledBad = 0;
    int correct = 0;
};

Score score_map(const Field& field, const SpotMap& map);

void render_result(const Field& field, const SpotMap& map, const Settings& settings, const std::string& pngPath);
