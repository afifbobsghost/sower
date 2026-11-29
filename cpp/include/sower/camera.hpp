#pragma once
#include <string>
#include <opencv2/core.hpp>

class Camera {
private:
    std::string source;
    void* capture = nullptr;

public:
    explicit Camera(const std::string& cameraSource);
    cv::Mat grab();
};
