/* Map of spots and visit order */
#include "sower/spot_map.hpp"
#include <fstream>
#include <iostream>

using namespace std;

SpotMap::SpotMap(int rows, int cols) : numRows(rows), numCols(cols), cells(rows * cols, UNSEEN) {
}

void SpotMap::set(int row, int col, int state) {
    cells[row * numCols + col] = state;
}

int SpotMap::get(int row, int col) const {
    return cells[row * numCols + col];
}

int SpotMap::count(int state) const {
    int total = 0;
    for (size_t i = 0; i < cells.size(); i++) {
        if (cells[i] == state) {
            total++;
        }
    }
    return total;
}

void SpotMap::save_csv(const string& path) const {
    ofstream file(path);
    for (int r = 0; r < numRows; r++) {
        for (int c = 0; c < numCols; c++) {
            file << get(r, c);
            if (c + 1 < numCols) {
                file << ","; //comma between numbers
            } else {
                file << "\n"; //new line at end of row
            }
        }
    }
}

void SpotMap::print() const {
    const char symbols[4] = {'.', 'o', 'X', 'S'};
    for (int r = 0; r < numRows; r++) {
        for (int c = 0; c < numCols; c++) {
            cout << symbols[get(r, c)] << ' ';
        }
        cout << '\n';
    }
}

void SpotMap::spot_of_visit(int visit, int cols, int& row, int& col) {
    row = visit / cols;
    int along = visit % cols; //how far along row
    if (row % 2 == 0) {
        col = along; //even rows left to right
    } else {
        col = cols - 1 - along; //odd rows right to left
    }
}
