#include "sower/camera.hpp"
#include <cctype>
#include <stdexcept>
#include <opencv2/imgcodecs.hpp>
#ifdef SOWER_HAS_VIDEOIO
#include <opencv2/videoio.hpp>
#endif

using namespace std;
using namespace cv;

static bool is_number(const string& text) {
    if (text.empty()) {
        return false;
    }
    for (size_t i = 0; i < text.size(); i++) {
        if (!isdigit((unsigned char)text[i])) {
            return false;
        }
    }
    return true;
}

Camera::Camera(const string& cameraSource) : source(cameraSource) {
    if (!is_number(source)) {
        return;
    }

#ifdef SOWER_HAS_VIDEOIO
    VideoCapture* cap = new VideoCapture(stoi(source));
    if (!cap->isOpened()) {
        delete cap;
        throw runtime_error("cannot open camera " + source);
    }
    capture = cap;
#else
    throw runtime_error("this build has no camera support (install libopencv-dev and rebuild)");
#endif
}

Mat Camera::grab() {
#ifdef SOWER_HAS_VIDEOIO
    if (capture) {
        VideoCapture* cap = (VideoCapture*)capture;
        Mat frame;
        for (int i = 0; i < 4; i++) {
            cap->grab();
        }
        cap->retrieve(frame);
        return frame;
    }
#endif
    return imread(source, IMREAD_COLOR);
}
