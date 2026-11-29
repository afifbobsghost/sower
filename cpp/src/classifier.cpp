/* Loads forest from train.py, p_good for a picture, steps match python/features.py */
#include "sower/classifier.hpp"
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <opencv2/imgproc.hpp>

using namespace std;
using namespace cv;

const int PICTURE_PX = 64; //picture shrunk to this
const int CROP_PX = 32; //middle part judged, ground under gate

//load forest file
Classifier::Classifier(const string& modelPath, double goodConfidence) : minConfidence(goodConfidence) {
    ifstream file(modelPath);
    if (!file) {
        throw runtime_error("cannot open model file " + modelPath + " (run python/train.py)");
    }

    int numTrees;
    file >> numTrees >> numFeatures; //file format from train.py, >> reads next number

    for (int t = 0; t < numTrees; t++) {
        Tree tree;
        int numNodes;
        file >> numNodes;

        for (int n = 0; n < numNodes; n++) {
            int left, right, feature;
            double threshold, pGood;
            file >> left >> right >> feature >> threshold >> pGood;
            //tree stored as parallel lists, node n has left[n], right[n], feature[n], threshold[n], pGood[n]
            //left == -1 means leaf, pGood is the tree's answer there
            tree.left.push_back(left);
            tree.right.push_back(right);
            tree.feature.push_back(feature);
            tree.threshold.push_back(threshold);
            tree.pGood.push_back(pGood);
        }
        trees.push_back(tree);
    }

    if (!file) {
        throw runtime_error("model file " + modelPath + " is damaged");
    }
}

//step 1, part of picture judged
Mat Classifier::prepare(const Mat& picture) {
    int side = min(picture.rows, picture.cols);
    Mat square = picture(Rect((picture.cols - side) / 2, (picture.rows - side) / 2, side, side)); //Rect crops without copying, shares pixels with picture

    if (side != PICTURE_PX) {
        Mat small;
        resize(square, small, Size(PICTURE_PX, PICTURE_PX), 0, 0, INTER_AREA); //INTER_AREA averages pixel blocks, best for shrinking
        square = small;
    }

    int start = (PICTURE_PX - CROP_PX) / 2;
    return square(Rect(start, start, CROP_PX, CROP_PX)).clone(); //clone copies so patch owns its pixels
}

//step 2, measure the patch in the same order as python/features.py
vector<double> Classifier::features(const Mat& patch) {
    vector<double> f;

    //mean and spread of B G R then H S V
    Mat hsv;
    //HSV is hue for colour, saturation for how colourful and value for how bright
    //separates colour from lighting better than BGR
    cvtColor(patch, hsv, COLOR_BGR2HSV);
    Mat images[2] = {patch, hsv};
    for (int k = 0; k < 2; k++) {
        Scalar mean, spread;
        meanStdDev(images[k], mean, spread); //mean and standard deviation of each channel
        for (int c = 0; c < 3; c++) {
            f.push_back(mean[c]);
        }
        for (int c = 0; c < 3; c++) {
            f.push_back(spread[c]);
        }
    }

    //brightness, roughness, edges, dark and washed out pixels
    Mat gray;
    cvtColor(patch, gray, COLOR_BGR2GRAY);
    Scalar grayMean, graySpread;
    meanStdDev(gray, grayMean, graySpread);

    Mat lap;
    //Laplacian measures how fast brightness changes, 2nd derivative
    //variance of it is high on rough ground, low on smooth soil
    Laplacian(gray, lap, CV_64F);
    Scalar lapMean, lapSpread;
    meanStdDev(lap, lapMean, lapSpread);
    double lapVar = lapSpread[0] * lapSpread[0]; //roughness

    Mat edges;
    //Canny edge detector, marks pixels where brightness jumps
    //60 and 120 are the weak and strong edge thresholds
    Canny(gray, edges, 60, 120);

    int pixels = patch.rows * patch.cols;
    int dark = 0, washedOut = 0;
    for (int r = 0; r < patch.rows; r++) {
        for (int c = 0; c < patch.cols; c++) {
            if (gray.at<uchar>(r, c) < 25) { //gray pixel under 25 of 255 is nearly black like shadow or debris
                dark++;
            }
            Vec3b px = patch.at<Vec3b>(r, c);
            if (max(px[0], max(px[1], px[2])) >= 250) { //any channel near 255 means glare, detail lost
                washedOut++;
            }
        }
    }

    double brightness = grayMean[0] + 1.0; //+1 so we never divide by 0, divide by brightness so lighting matters less
    f.push_back(grayMean[0]);
    f.push_back(graySpread[0] / brightness);
    f.push_back(lapVar);
    f.push_back(lapVar / (brightness * brightness));
    f.push_back(countNonZero(edges) / double(pixels));
    f.push_back(dark / double(pixels));
    f.push_back(washedOut / double(pixels));

    //log(B/G) and log(R/G), less affected by lighting
    vector<double> blueGreen, redGreen;
    for (int r = 0; r < patch.rows; r++) {
        for (int c = 0; c < patch.cols; c++) {
            Vec3b px = patch.at<Vec3b>(r, c);
            blueGreen.push_back(log((px[0] + 1.0) / (px[1] + 1.0))); //+1 so log never gets 0, ratio of colours stays steady when light gets darker
            redGreen.push_back(log((px[2] + 1.0) / (px[1] + 1.0)));
        }
    }

    vector<double>* ratios[2] = {&blueGreen, &redGreen}; //pointers so one loop handles both lists
    for (int k = 0; k < 2; k++) {
        double sum = 0;
        for (int i = 0; i < pixels; i++) {
            sum += (*ratios[k])[i];
        }
        double mean = sum / pixels;

        double squares = 0;
        for (int i = 0; i < pixels; i++) {
            squares += ((*ratios[k])[i] - mean) * ((*ratios[k])[i] - mean);
        }
        f.push_back(mean);
        f.push_back(sqrt(squares / pixels));
    }

    return f;
}

//step 3, trees vote, p_good is average
double Classifier::p_good_of_features(const vector<double>& f) const {
    if (int(f.size()) != numFeatures) {
        throw runtime_error("the model expects a different number of features");
    }

    double total = 0;
    for (size_t t = 0; t < trees.size(); t++) {
        const Tree& tree = trees[t];
        int node = 0;
        while (tree.left[node] != -1) { //until a leaf
            float value = float(f[tree.feature[node]]); //scikit-learn compares float32 values
            if (value <= tree.threshold[node]) {
                node = tree.left[node];
            } else {
                node = tree.right[node];
            }
        }
        total += tree.pGood[node];
    }

    return total / trees.size(); //average of all trees, the share of trees that voted good
}

double Classifier::p_good(const Mat& picture) const {
    return p_good_of_features(features(prepare(picture)));
}

Verdict Classifier::judge(const Mat& picture) const {
    Verdict v;
    v.pGood = p_good(picture);
    v.good = v.pGood >= minConfidence;
    return v;
}
