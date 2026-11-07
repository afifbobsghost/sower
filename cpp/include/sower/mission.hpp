#pragma once
#include "sower/classifier.hpp"
#include "sower/robot.hpp"
#include "sower/settings.hpp"
#include "sower/spot_map.hpp"

SpotMap run_mission(Robot& robot, const Classifier& classifier, const Settings& settings);
