/* Picture from usb camera or file */
#include "sower/camera.hpp"
#include <cctype>
#include <stdexcept>
#include <opencv2/imgcodecs.hpp>
#ifdef SOWER_HAS_VIDEOIO
#include <opencv2/videoio.hpp>
#endif

using namespace std;
using namespace cv;

//true if only digits
static bool is_number(const string& text) {
    if (text.empty()) {
        return false;
    }
    for (size_t i = 0; i < text.size(); i++) {
        if (!isdigit((unsigned char)text[i])) { //cast to unsigned char, isdigit breaks on negative values
            return false;
        }
    }
    return true;
}

Camera::Camera(const string& cameraSource) : source(cameraSource) {
    if (!is_number(source)) { //picture file, nothing to open
        return;
    }

#ifdef SOWER_HAS_VIDEOIO
    VideoCapture* cap = new VideoCapture(stoi(source)); //new makes it on the heap so it lives after the constructor, delete it ourselves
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
        VideoCapture* cap = (VideoCapture*)capture; //void pointer is turned back to the real type, it is hidden in the header so the header only needs opencv core
        Mat frame;
        for (int i = 0; i < 4; i++) { //drop old frames
            cap->grab(); //grab reads a frame, retrieve below decodes it
        }
        cap->retrieve(frame);
        return frame;
    }
#endif
    return imread(source, IMREAD_COLOR);
}
