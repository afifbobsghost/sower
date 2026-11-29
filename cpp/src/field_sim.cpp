/* True field, simulated robot, recorder, score, result picture. This code was inspired by the MTE301 Lab repository, https://github.com/TakShimoda/MTE301_Lab. Citations are made in the report */
#include "sower/field_sim.hpp"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

using namespace std;
using namespace cv;

//Field, random objects at least occupancyTol_m apart
Field::Field(const Settings& settings, unsigned seed) : s(settings) {
    numCols = int(round(s.fieldW_m / s.cell_m)); //field size in cells
    numRows = int(round(s.fieldH_m / s.cell_m));
    cells.assign(numRows * numCols, 0);

    mt19937 random(seed); //mt19937 is a random number generator, same seed gives same numbers
    int smallest = int(round(s.minObjSize_m / s.cell_m));
    int biggest = int(round(s.maxObjSize_m / s.cell_m));
    uniform_int_distribution<int> size(smallest, biggest); //gives random whole numbers from smallest to biggest

    int placed = 0;
    for (int attempt = 0; attempt < 1000 && placed < s.numObjects; attempt++) { //gives up after 1000 tries so it cannot loop forever
        Object o;
        o.width = size(random);
        o.height = size(random);
        o.x = uniform_int_distribution<int>(0, numCols - o.width)(random);
        o.y = uniform_int_distribution<int>(0, numRows - o.height)(random);

        if (is_occupied(o)) { //too close, try again
            continue;
        }
        occupy_grid(o);
        placed++;
    }
}

bool Field::is_occupied(const Object& o) const {
    int gap = int(ceil(s.occupancyTol_m / s.cell_m)); //cells of space needed around object
    for (int r = o.y - gap; r < o.y + o.height + gap; r++) {
        for (int c = o.x - gap; c < o.x + o.width + gap; c++) {
            if (r >= 0 && r < numRows && c >= 0 && c < numCols && cells[r * numCols + c] != 0) {
                return true;
            }
        }
    }
    return false;
}

void Field::occupy_grid(const Object& o) {
    for (int r = o.y; r < o.y + o.height; r++) {
        for (int c = o.x; c < o.x + o.width; c++) {
            cells[r * numCols + c] = 1;
        }
    }
}

void Field::spot_xy(int row, int col, double& x, double& y) const {
    x = s.firstSpot_x_m + col * s.spacing_m;
    y = s.firstSpot_y_m + row * s.rowSpacing_m;
}

bool Field::spot_is_bad(int row, int col) const {
    double x, y;
    spot_xy(row, col, x, y);

    //cells inside square model looks at
    int firstRow = int(floor((y - s.lookHalf_m) / s.cell_m));
    int lastRow = int(floor((y + s.lookHalf_m) / s.cell_m));
    int firstCol = int(floor((x - s.lookHalf_m) / s.cell_m));
    int lastCol = int(floor((x + s.lookHalf_m) / s.cell_m));

    for (int r = firstRow; r <= lastRow; r++) {
        for (int c = firstCol; c <= lastCol; c++) {
            if (r >= 0 && r < numRows && c >= 0 && c < numCols && cells[r * numCols + c] != 0) {
                return true;
            }
        }
    }
    return false;
}

void Field::write_csv(const string& path) const {
    ofstream file(path);
    for (int r = 0; r < numRows; r++) {
        for (int c = 0; c < numCols; c++) {
            file << cells[r * numCols + c];
            if (c + 1 < numCols) {
                file << ",";
            } else {
                file << "\n";
            }
        }
    }
}

//SimRobot, moves perfectly, photo from truth
SimRobot::SimRobot(const Settings& settings, const Field& field, const vector<Mat>& goodPhotos,
                   const vector<Mat>& badPhotos, unsigned seed)
    : s(settings), field(field), good(goodPhotos), bad(badPhotos), random(seed), noiseRandom(seed) { //initializer list, sets members before the constructor body runs
    if (good.empty() || bad.empty()) {
        throw runtime_error("the simulator needs photos in " + s.photos + "/good and /bad");
    }
}

bool SimRobot::next_spot() {
    if (visit >= s.rows * s.cols) {
        return false;
    }
    visit++;
    return true;
}

Mat SimRobot::look() {
    if (shownVisit != visit) { //new spot, pick one photo
        int row, col;
        SpotMap::spot_of_visit(visit - 1, s.cols, row, col);
        const vector<Mat>& photos = field.spot_is_bad(row, col) ? bad : good; //pick the bad or good list, & means no copy
        photo = photos[uniform_int_distribution<int>(0, photos.size() - 1)(random)]; //random photo picked once per spot
        shownVisit = visit;
    }

    //noise needs negatives and photo is 0 to 255, so signed 16 bit CV_16SC3 is used
    //Gaussian noise with mean 0 and cameraNoise as standard deviation
    Mat noise(photo.size(), CV_16SC3);
    Mat wide, noisy;
    noiseRandom.fill(noise, RNG::NORMAL, 0, s.cameraNoise);
    photo.convertTo(wide, CV_16SC3);
    wide += noise;
    wide.convertTo(noisy, CV_8UC3); //also clips to 0 to 255
    return noisy;
}

//RecordingRobot, copies photos and p_good into trace
RecordingRobot::RecordingRobot(Robot& innerRobot, const Classifier& classifier, Trace& trace)
    : inner(innerRobot), model(classifier), record(trace) {
}

bool RecordingRobot::next_spot() {
    bool more = inner.next_spot();
    if (more) {
        record.visits.push_back({});
    }
    return more;
}

Mat RecordingRobot::look() {
    Mat photo = inner.look();
    record.visits.back().push_back({photo, model.p_good(photo)}); //back() is the current spot, remember photo and what model said
    return photo;
}

vector<Mat> load_photos(const string& folder) { //every png and jpg in folder
    vector<string> paths;
    for (const auto& entry : filesystem::directory_iterator(folder)) { //loops over every file in the folder
        string ext = entry.path().extension().string();
        if (ext == ".png" || ext == ".jpg" || ext == ".jpeg") {
            paths.push_back(entry.path().string());
        }
    }

    vector<Mat> photos;
    for (size_t i = 0; i < paths.size(); i++) {
        Mat picture = imread(paths[i], IMREAD_COLOR);
        if (!picture.empty()) {
            photos.push_back(picture);
        }
    }
    return photos;
}

//score and result picture
Score score_map(const Field& field, const SpotMap& map) {
    Score score;
    for (int r = 0; r < map.rows(); r++) {
        for (int c = 0; c < map.cols(); c++) {
            int state = map.get(r, c);
            bool bad = field.spot_is_bad(r, c);
            bool calledGood = (state == GOOD || state == PLANTED); //model said good

            score.spots++;
            if (bad) {
                score.badSpots++;
            } else {
                score.goodSpots++;
            }

            if (state == PLANTED) {
                score.planted++;
                if (bad) {
                    score.plantedOnBad++;
                }
            }

            if (bad && calledGood) {
                score.badCalledGood++;
            }
            if (!bad && state == BAD) {
                score.goodCalledBad++;
            }
            if ((bad && state == BAD) || (!bad && calledGood)) {
                score.correct++;
            }
        }
    }
    return score;
}

void render_result(const Field& field, const SpotMap& map, const Settings& s, const string& pngPath) {
    const int px = 6; //pixels per cell
    Mat truth(field.rows() * px, field.cols() * px, CV_8UC3, Scalar(200, 235, 200));
    Mat decided(truth.rows, truth.cols, CV_8UC3, Scalar(235, 235, 235));

    for (int r = 0; r < field.rows(); r++) {
        for (int c = 0; c < field.cols(); c++) {
            if (field.cell(r, c) != 0) {
                rectangle(truth, Rect(c * px, r * px, px, px), Scalar(70, 70, 70), FILLED);
            }
        }
    }

    for (int r = 0; r < map.rows(); r++) {
        for (int c = 0; c < map.cols(); c++) {
            double x, y;
            field.spot_xy(r, c, x, y);
            Point centre(int(x / s.cell_m * px), int(y / s.cell_m * px));
            int state = map.get(r, c);
            bool bad = field.spot_is_bad(r, c);

            Scalar colour(160, 160, 160); //never visited
            if (state == GOOD) {
                colour = Scalar(120, 200, 120);
            } else if (state == BAD) {
                colour = Scalar(60, 60, 220);
            } else if (state == PLANTED) {
                colour = Scalar(0, 130, 0);
            }
            circle(decided, centre, 13, colour, FILLED);
            circle(truth, centre, 13, bad ? Scalar(60, 60, 220) : Scalar(0, 130, 0), 2); //truth

            bool wrong = (bad && (state == GOOD || state == PLANTED)) || (!bad && state == BAD);
            if (wrong) {
                circle(truth, centre, 17, Scalar(0, 0, 255), 3); //model mistake
            }
        }
    }

    Mat both(truth.rows, truth.cols * 2 + 20, CV_8UC3, Scalar(255, 255, 255));
    truth.copyTo(both(Rect(0, 0, truth.cols, truth.rows)));
    decided.copyTo(both(Rect(truth.cols + 20, 0, decided.cols, decided.rows)));
    imwrite(pngPath, both);
}
