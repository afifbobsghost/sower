/* C++ features and p_good must match Python that trained the forest, numbers in golden_model.txt */
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>
#include <opencv2/imgcodecs.hpp>
#include "sower/classifier.hpp"

using namespace std;

int main() {
    Classifier classifier("models/forest.txt", 0.7);
    ifstream golden("cpp/tests/golden_model.txt");
    if (!golden) {
        cout << "FAIL: cannot open cpp/tests/golden_model.txt (run from the project folder)\n";
        return 1;
    }

    string line;
    int photos = 0, failures = 0;
    double worstFeature = 0, worstP = 0;

    while (getline(golden, line)) {
        istringstream in(line);
        string name;
        double pythonP;
        in >> name >> pythonP;
        vector<double> pythonF(23);
        for (int i = 0; i < 23; i++) {
            in >> pythonF[i];
        }

        cv::Mat picture = cv::imread("photos/test/" + name, cv::IMREAD_COLOR);
        if (picture.empty()) {
            cout << "FAIL: cannot read photos/test/" << name << "\n";
            return 1;
        }

        //23 features
        vector<double> f = Classifier::features(Classifier::prepare(picture));
        for (int i = 0; i < 23; i++) {
            double scale = max(1.0, fabs(pythonF[i]));
            double difference = fabs(f[i] - pythonF[i]) / scale;
            if (difference > worstFeature) {
                worstFeature = difference;
            }
            if (difference > 1e-3) {
                cout << "FAIL: " << name << " feature " << i << " C++ " << f[i] << " Python " << pythonF[i] << "\n";
                failures++;
            }
        }

        //p_good
        double p = classifier.p_good(picture);
        if (fabs(p - pythonP) > worstP) {
            worstP = fabs(p - pythonP);
        }
        if (fabs(p - pythonP) > 0.02) {
            cout << "FAIL: " << name << " p_good C++ " << p << " Python " << pythonP << "\n";
            failures++;
        }
        photos++;
    }

    cout << photos << " photos, worst feature difference " << worstFeature << ", worst p_good difference " << worstP << "\n";
    if (failures > 0 || photos == 0) {
        cout << "FAILED\n";
        return 1;
    }
    cout << "PASSED\n";
    return 0;
}
