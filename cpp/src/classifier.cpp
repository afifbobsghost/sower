#include "sower/classifier.hpp"
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <opencv2/imgproc.hpp>

using namespace std;
using namespace cv;

const int PICTURE_PX = 64;
const int CROP_PX = 32;

Classifier::Classifier(const string& modelPath, double goodConfidence) : minConfidence(goodConfidence) {
    ifstream file(modelPath);
    if (!file) {
        throw runtime_error("cannot open model file " + modelPath + " (run python/train.py)");
    }

    int numTrees;
    file >> numTrees >> numFeatures;

    for (int t = 0; t < numTrees; t++) {
        Tree tree;
        int numNodes;
        file >> numNodes;

        for (int n = 0; n < numNodes; n++) {
            int left, right, feature;
            double threshold, pGood;
            file >> left >> right >> feature >> threshold >> pGood;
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

Mat Classifier::prepare(const Mat& picture) {
    int side = min(picture.rows, picture.cols);
    Mat square = picture(Rect((picture.cols - side) / 2, (picture.rows - side) / 2, side, side));

    if (side != PICTURE_PX) {
        Mat small;
        resize(square, small, Size(PICTURE_PX, PICTURE_PX), 0, 0, INTER_AREA);
        square = small;
    }

    int start = (PICTURE_PX - CROP_PX) / 2;
    return square(Rect(start, start, CROP_PX, CROP_PX)).clone();
}

vector<double> Classifier::features(const Mat& patch) {
    vector<double> f;

    Mat hsv;
    cvtColor(patch, hsv, COLOR_BGR2HSV);
    Mat images[2] = {patch, hsv};
    for (int k = 0; k < 2; k++) {
        Scalar mean, spread;
        meanStdDev(images[k], mean, spread);
        for (int c = 0; c < 3; c++) {
            f.push_back(mean[c]);
        }
        for (int c = 0; c < 3; c++) {
            f.push_back(spread[c]);
        }
    }

    Mat gray;
    cvtColor(patch, gray, COLOR_BGR2GRAY);
    Scalar grayMean, graySpread;
    meanStdDev(gray, grayMean, graySpread);

    Mat lap;
    Laplacian(gray, lap, CV_64F);
    Scalar lapMean, lapSpread;
    meanStdDev(lap, lapMean, lapSpread);
    double lapVar = lapSpread[0] * lapSpread[0];

    Mat edges;
    Canny(gray, edges, 60, 120);

    int pixels = patch.rows * patch.cols;
    int dark = 0, washedOut = 0;
    for (int r = 0; r < patch.rows; r++) {
        for (int c = 0; c < patch.cols; c++) {
            if (gray.at<uchar>(r, c) < 25) {
                dark++;
            }
            Vec3b px = patch.at<Vec3b>(r, c);
            if (max(px[0], max(px[1], px[2])) >= 250) {
                washedOut++;
            }
        }
    }

    double brightness = grayMean[0] + 1.0;
    f.push_back(grayMean[0]);
    f.push_back(graySpread[0] / brightness);
    f.push_back(lapVar);
    f.push_back(lapVar / (brightness * brightness));
    f.push_back(countNonZero(edges) / double(pixels));
    f.push_back(dark / double(pixels));
    f.push_back(washedOut / double(pixels));

    vector<double> blueGreen, redGreen;
    for (int r = 0; r < patch.rows; r++) {
        for (int c = 0; c < patch.cols; c++) {
            Vec3b px = patch.at<Vec3b>(r, c);
            blueGreen.push_back(log((px[0] + 1.0) / (px[1] + 1.0)));
            redGreen.push_back(log((px[2] + 1.0) / (px[1] + 1.0)));
        }
    }

    vector<double>* ratios[2] = {&blueGreen, &redGreen};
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

double Classifier::p_good_of_features(const vector<double>& f) const {
    if (int(f.size()) != numFeatures) {
        throw runtime_error("the model expects a different number of features");
    }

    double total = 0;
    for (size_t t = 0; t < trees.size(); t++) {
        const Tree& tree = trees[t];
        int node = 0;
        while (tree.left[node] != -1) {
            float value = float(f[tree.feature[node]]);
            if (value <= tree.threshold[node]) {
                node = tree.left[node];
            } else {
                node = tree.right[node];
            }
        }
        total += tree.pGood[node];
    }

    return total / trees.size();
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
