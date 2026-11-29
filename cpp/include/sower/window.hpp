/* The simulator windows, one shows the true field and the truck moving, the other shows the map the truck has built. This code was inspired by the MTE301 Lab repository, https://github.com/TakShimoda/MTE301_Lab. Citations are made in the report */
#pragma once
#include <string>
#include "sower/field_sim.hpp"


//replays a finished simulation, speed 1 is normal and 2 is twice as fast
//if snapshotPrefix is not empty nothing is shown, the pictures after spot snapshotSpot are saved as <prefix>_truth.png and <prefix>_map.png, 0 is the last spot
void show_window(const Field& field, const SpotMap& map, const Trace& trace, const Settings& settings, int speed,
                 const std::string& snapshotPrefix, int snapshotSpot);
