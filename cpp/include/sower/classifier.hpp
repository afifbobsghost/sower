#pragma once
#include <string>
#include <vector>
#include <opencv2/core.hpp>

struct Verdict {
    bool good;
    double pGood;
};

class Classifier {
public:
    Classifier(const std::string& modelPath, double goodConfidence);

    Verdict judge(const cv::Mat& picture) const;
    double p_good(const cv::Mat& picture) const;

    static cv::Mat prepare(const cv::Mat& picture);
    static std::vector<double> features(const cv::Mat& patch);
    double p_good_of_features(const std::vector<double>& f) const;

private:
    struct Tree {
        std::vector<int> left, right, feature;
        std::vector<double> threshold, pGood;
    };
    std::vector<Tree> trees;
    int numFeatures = 0;
    double minConfidence;
};
