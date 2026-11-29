/* Visits every spot, looks, decides, plants, fills the map */
#pragma once
#include "sower/classifier.hpp"
#include "sower/robot.hpp"
#include "sower/settings.hpp"
#include "sower/spot_map.hpp"


SpotMap run_mission(Robot& robot, const Classifier& classifier, const Settings& settings); //order is SpotMap::spot_of_visit
