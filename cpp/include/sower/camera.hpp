/* Gets one picture, number is usb camera, else picture file */
#pragma once
#include <string>
#include <opencv2/core.hpp>


class Camera {
private:
    std::string source;
    void* capture = nullptr; //void* hides the OpenCV type, cast back in camera.cpp

public:
    explicit Camera(const std::string& cameraSource);
    cv::Mat grab(); //one picture, empty if failed
};
