/* Route order and counting of spot map */
#include <iostream>
#include "sower/spot_map.hpp"

using namespace std;

int failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        cout << "FAIL: " << what << "\n";
        failures++;
    }
}

int main() {
    int row, col;

    SpotMap::spot_of_visit(0, 7, row, col);
    check(row == 0 && col == 0, "visit 0 is the top left");
    SpotMap::spot_of_visit(6, 7, row, col);
    check(row == 0 && col == 6, "visit 6 ends row 0");
    SpotMap::spot_of_visit(7, 7, row, col);
    check(row == 1 && col == 6, "row 1 starts at the right (the truck reverses)");
    SpotMap::spot_of_visit(13, 7, row, col);
    check(row == 1 && col == 0, "row 1 ends at the left");
    SpotMap::spot_of_visit(14, 7, row, col);
    check(row == 2 && col == 0, "row 2 starts at the left");

    SpotMap map(4, 7);
    check(map.count(UNSEEN) == 28, "a new map is all unseen");
    map.set(1, 2, GOOD);
    map.set(1, 3, BAD);
    map.set(2, 0, PLANTED);
    check(map.get(1, 2) == GOOD && map.get(1, 3) == BAD && map.get(2, 0) == PLANTED, "set and get");
    check(map.count(UNSEEN) == 25 && map.count(BAD) == 1, "counts");

    if (failures > 0) {
        cout << "FAILED\n";
        return 1;
    }
    cout << "PASSED\n";
    return 0;
}
