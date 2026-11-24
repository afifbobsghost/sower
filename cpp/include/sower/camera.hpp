#pragma once
#include <string>
#include <opencv2/core.hpp>

class Camera {
public:
    explicit Camera(const std::string& cameraSource);
    cv::Mat grab();

private:
    std::string source;
    void* capture = nullptr;
};
