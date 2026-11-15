# S.O.W.E.R. reforestation truck (MTE301)

A truck that drives a grid of planting spots, looks at the ground at each spot, decides good or bad to plant and drops a seed on the
good ones, and builds a map of the area: where it could plant and where it could not.

```
Raspberry Pi 4 (C++)                       XIAO ESP32-C3 (sower_truck.ino)
  NEXT  ------------------------------->    drive to the next spot (gyro heading hold, S-curve between rows)
        <-------------------------------    ARRIVED 5
  take a picture, random forest: good?
  DROP  ------------------------------->    open the seed gate
        <-------------------------------    DROPPED
```

The Pi only decides. The firmware does all the driving (no wheel sensors, so distance is speed x time and the heading comes from a gyro).
The truck always points the same way: row 0 forward, row 1 in reverse, an S-curve moves it from one row to the next.

## Folders
| | |
|---|---|
| `settings.txt` | the numbers the Pi program reads (route, model, threshold) |
| `firmware/sower_truck/sower_truck.ino` | the truck program (read its header: pins, protocol) |
| `firmware/tests/` | the `.ino` compiled on a PC against a pretend truck |
| `python/` | `make_stand_in_photos.py` (made-up ground until real photos exist), `features.py`, `train.py` (photos to `models/forest.txt`) |
| `cpp/` | the Pi program: `classifier` (reads the forest), `spot_map` (the map), `mission` (the decision loop), `field_sim` (simulator); app `run_sim`; tests |

## Build and test
```
sudo apt install build-essential cmake libopencv-dev python3-pip
pip install -r python/requirements.txt --break-system-packages
python python/make_stand_in_photos.py --out photos      # photos/{train,test}/{good,bad}
python python/train.py                                  # writes models/forest.txt and cpp/tests/golden_model.txt
cd cpp && mkdir -p build && cd build && cmake .. && make -j4 && ctest --output-on-failure && cd ../..
cpp/build/run_sim --seeds 12 13 14 --render out         # scores + pictures (make the folder `out` first)
g++ -std=c++17 -O1 -Ifirmware/tests/mock firmware/tests/test_truck.cpp -o /tmp/test_truck && /tmp/test_truck
```
Run everything from this folder (the tests look for `settings.txt`, `models/` and `photos/` here).

The simulator moves the truck perfectly, because it exists only to test whether the model can tell good ground from bad. It is built
the way the MTE301 lab simulator is built and cites it.

- `python/features.py` and `cpp/src/classifier.cpp` compute the same 23 numbers; `test_classifier` checks the C++ answer matches Python on
  the photos in `cpp/tests/golden_model.txt`.
- `train.py` prints a table of what each `goodConfidence` would cost on the test photos.
