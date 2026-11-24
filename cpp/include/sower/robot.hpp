#pragma once
#include <opencv2/core.hpp>

class Robot {
public:
    virtual ~Robot() {}
    virtual bool next_spot() = 0;
    virtual cv::Mat look() = 0;
    virtual void drop() = 0;
    virtual void stop() {}
};
