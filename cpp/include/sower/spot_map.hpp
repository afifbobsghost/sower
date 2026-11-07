#pragma once
#include <string>
#include <vector>

enum SpotState {
    UNSEEN = 0,
    GOOD = 1,
    BAD = 2,
    PLANTED = 3
};

class SpotMap {
public:
    SpotMap(int rows, int cols);
    void set(int row, int col, int state);
    int get(int row, int col) const;
    int count(int state) const;
    int rows() const { return numRows; }
    int cols() const { return numCols; }
    void save_csv(const std::string& path) const;
    void print() const;

    static void spot_of_visit(int visit, int cols, int& row, int& col);

private:
    int numRows, numCols;
    std::vector<int> cells;
};
