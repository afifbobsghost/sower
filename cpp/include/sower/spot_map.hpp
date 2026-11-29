/* Map of planting spots, what model decided */
#pragma once
#include <string>
#include <vector>


enum SpotState {
    UNSEEN = 0, //not visited
    GOOD = 1, //ground is good but no seed because the hopper is empty
    BAD = 2, //ground bad
    PLANTED = 3 //good and seed dropped
};


class SpotMap {
private:
    int numRows, numCols;
    std::vector<int> cells;

public:
    SpotMap(int rows, int cols);
    void set(int row, int col, int state);
    int get(int row, int col) const;
    int count(int state) const; //spots in this state
    int rows() const { return numRows; }
    int cols() const { return numCols; }
    void save_csv(const std::string& path) const; //one line per row
    void print() const; //terminal map: . unseen, o good, X bad, S planted

    //row 0 left to right, row 1 right to left...
    static void spot_of_visit(int visit, int cols, int& row, int& col); //n-th spot visited to row and column
};
