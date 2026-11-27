# Code tour (read in this order)

1. `cpp/include/sower/robot.hpp`: the three things the mission asks of a robot (go to the next spot, look, drop). Simulator and truck both implement it.
2. `cpp/src/mission.cpp`: the whole decision loop in 20 lines.
3. `cpp/src/classifier.cpp`: picture -> 23 numbers -> 60 decision trees read from `models/forest.txt` -> `p_good`.
4. `cpp/src/spot_map.cpp`: the map and the visiting order (even rows left to right, odd rows right to left).
5. `cpp/src/field_sim.cpp`: the simulator (lab style): random objects, a grid, a robot that shows a photo of what is under it, the score, the picture.
5b. `cpp/src/window.cpp`: the live SFML windows (lab style) that replay a finished simulation, including what the model saw at each spot (`RecordingRobot` in `field_sim.cpp` writes the photos and p_good down); `python/make_dashboard.py` makes the web page version.
6. `cpp/src/truck_robot.cpp`, `serial_port.cpp`: the text protocol to the ESP32.
7. `firmware/sower_truck/sower_truck.ino`: command parser, `plan_next_spot` (the route), `mission_step` (driving), `control_step` (10 ms loop).
8. `python/features.py` and `cpp/src/classifier.cpp`: the same 23 features in two languages; `test_classifier` proves they agree.
