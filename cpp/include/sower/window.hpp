#pragma once
#include <string>
#include "sower/field_sim.hpp"

void show_window(const Field& field, const SpotMap& map, const Trace& trace, const Settings& settings, int speed,
                 const std::string& snapshotPrefix, int snapshotSpot);
