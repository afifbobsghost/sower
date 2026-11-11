# S.O.W.E.R. reforestation truck (MTE301)

A truck that drives a grid of planting spots, looks at the ground at each spot, decides good or bad to plant and drops a seed on the
good ones, and builds a map of the area: where it could plant and where it could not.

Plan: a camera on a Raspberry Pi looks at the ground under the seed gate, a classifier says good or bad, an ESP32 drives the truck.

## Folders
| | |
|---|---|
| `settings.txt` | the numbers the Pi program reads (route, model, threshold) |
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
```
Run everything from this folder (the tests look for `settings.txt`, `models/` and `photos/` here).

The simulator moves the truck perfectly, because it exists only to test whether the model can tell good ground from bad. It is built
the way the MTE301 lab simulator is built and cites it.

- `python/features.py` and `cpp/src/classifier.cpp` compute the same 23 numbers; `test_classifier` checks the C++ answer matches Python on
  the photos in `cpp/tests/golden_model.txt`.
- `train.py` prints a table of what each `goodConfidence` would cost on the test photos.
