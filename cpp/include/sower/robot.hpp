/* What the Pi needs from truck, TruckRobot and SimRobot both do it */
#pragma once
#include <opencv2/core.hpp>


//interface, a class that only says what a robot must do
//TruckRobot and SimRobot each fill in the functions, so mission code works with either
class Robot {
public:
    virtual ~Robot() {} //virtual destructor so deleting through a Robot pointer cleans up the real type
    virtual bool next_spot() = 0; //= 0 means no body here, each robot must write its own
    virtual cv::Mat look() = 0; //picture of ground under gate
    virtual void drop() = 0; //drop one seed
    virtual void stop() {} //stop motor
};
