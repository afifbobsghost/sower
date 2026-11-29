/* Decides good or bad ground from a picture, same steps as python/features.py */
#pragma once
#include <string>
#include <vector>
#include <opencv2/core.hpp>


struct Verdict {
    bool good; //true means plant
    double pGood; //how sure ground is good, 0 to 1
};


//random forest, many decision trees
//each tree asks yes/no questions about the 23 numbers, ends at a leaf with a p_good
//forest p_good is the average of all trees
class Classifier {
private:
    //one decision tree, lists indexed by node
    struct Tree {
        std::vector<int> left, right, feature; //left is -1 at a leaf
        std::vector<double> threshold, pGood;
    };
    std::vector<Tree> trees;
    int numFeatures = 0;
    double minConfidence;

public:
    Classifier(const std::string& modelPath, double goodConfidence); //model file from train.py, plant if pGood >= goodConfidence
    Verdict judge(const cv::Mat& picture) const; //any size picture
    double p_good(const cv::Mat& picture) const;

    //public so test can check each step
    static cv::Mat prepare(const cv::Mat& picture); //centre square, 64 x 64, middle 32 x 32
    static std::vector<double> features(const cv::Mat& patch); //32 x 32 patch to 23 numbers
    double p_good_of_features(const std::vector<double>& f) const; //forest p_good from 23 numbers
};
