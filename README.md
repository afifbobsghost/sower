# S.O.W.E.R. reforestation truck (MTE301)

A truck that drives a grid of planting spots, **looks at the ground at each spot, decides good or bad to plant, drops a seed on the
good ones, and builds a map of the area**: where it could plant and where it could not.

```
Raspberry Pi 4 (C++)                       XIAO ESP32-C3 (sower_truck.ino)
  NEXT  ------------------------------->    drive to the next spot (gyro heading hold, S-curve between rows)
        <-------------------------------    ARRIVED 5
  take a picture, random forest: good?
  DROP  ------------------------------->    open the seed gate
        <-------------------------------    DROPPED
  SpotMap: UNSEEN / GOOD / BAD / PLANTED  -> map.csv
```

The Pi only decides. The firmware does all the driving (and all the messy real-world handling: no wheel sensors, gyro drift, ESC
quirks, radio override). The simulator moves the truck perfectly, because it exists only to test whether the model can tell good ground
from bad. It is built the way the MTE301 lab simulator is built and cites it.

## Folders
| | |
|---|---|
| `settings.txt` | every number you may want to change (route, field, model, threshold) |
| `cpp/` | the Pi program: `classifier`, `spot_map`, `mission`, `field_sim` (simulator), `camera`, `serial_port`, `truck_robot`; apps `run_sim`, `run_truck`; tests |
| `firmware/sower_truck/sower_truck.ino` | the truck program (read its header: pins, protocol, calibration) |
| `firmware/tests/` | the `.ino` compiled on a PC against a pretend truck |
| `python/` | `train.py` (photos to `models/forest.txt`), `evaluate.py` (cross-validation, confusion matrix, noise test, feature importance), `features.py`, `capture_photos.py`, stand-in photo generator |
| `photos/{train,test}/{good,bad}` | labelled pictures of the ground (stand-in pictures for now) |
| (window) | the map window has a strip under the map: the camera photo, the 32x32 patch the model judges, p_good of every photo taken, the threshold, and the model's decision beside the truth |
| `out/dashboard.html` | made by `python/make_dashboard.py` from the `run_sim --render out` files: per-field scores, the true ground vs the decisions, a replay of the truck's visits |
| `docs/results.md` | the numbers for the report |

## Build and test (Linux or WSL2)

Run every command from the project folder (the one with `settings.txt`).

**1. Install**
```
sudo apt install build-essential cmake libopencv-dev libsfml-dev python3-pip
pip install -r python/requirements.txt --break-system-packages
```

**2. Build and run the tests** (4 tests, about 30 seconds)
```
cmake -S cpp -B cpp/build
cmake --build cpp/build -j
cd cpp/build && ctest --output-on-failure && cd ../..
```
All 4 tests should pass: `test_spot_map`, `test_classifier` (C++ matches the Python model), `test_sim` and `test_serial`.

**3. Run the simulator**
```
cpp/build/run_sim --seeds 116                   # one field, prints the score
cpp/build/run_sim --seeds 100 101 102 103       # several fields
cpp/build/run_sim --seeds 116 --window          # watch it, p = pause, arrows = step, Esc = close
mkdir -p out
cpp/build/run_sim --seeds 12 --snapshot out/fig # save the windows as pictures
```
`--window` needs SFML 2 or 3. CMake prints `SFML found, run_sim --window is on` when it is available.

**4. Train and evaluate the model** (optional, `models/forest.txt` is already trained)
```
python3 python/train.py       # a few minutes, prints nothing until the end
python3 python/evaluate.py    # cross-validation, confusion matrix, noise test, feature importance
```

**5. Test the truck program on a PC**
```
g++ -std=c++17 -O1 -Ifirmware/tests/mock firmware/tests/test_truck.cpp -o /tmp/test_truck && /tmp/test_truck
```

**Expected result:** `run_sim --seeds 116` plants 19 of 21 spots with none on bad ground, and the map is 100% correct.

## On the truck
1. **Flash** `sower_truck.ino` (board XIAO_ESP32C3, USB CDC On Boot enabled). Wheels OFF the ground for every first test.
2. **Serial Monitor** (115200, Newline): `HELLO`, `GYRO`, `STEER 15` / `STEER 0`. Set `STEER_CENTER_US` so `STEER 0` is straight; flip
   `STEER_SIGN` / `GYRO_Z_SIGN` if a direction is wrong (turn the truck left by hand: heading must rise).
3. **Calibrate speed** on the floor: `GO 1000`, measure the real distance, `V_RUN_new = V_RUN_old * real / virtual`; do the same with `GO -1000`.
   Also check `ARC_DELTA_DEG` (18 deg) is a steering angle the truck can really hold.
4. **Photos:** mount the camera over the gate, `python python/capture_photos.py --camera 0 --out photos/train` (good = 1, bad = 2-5);
   collect about 20% separately into `photos/test`. `python python/train.py` prints the threshold table: pick `goodConfidence`.
5. **Pi program:** `cpp/build/run_truck --settings settings.txt` (add `--camera some.jpg` to test the decision without a camera).
   Switch the radio to AUTO. Flip it back to MANUAL at any time to take over.

## Honest limits
- Real truck, 30 Nov 2026: the first row (7 spots) ran with correct plant and skip decisions. The S-curve row change did not complete (loose gyro connector, stray radio pulses). The full multi-row mission has run only in the simulator.
- Photos are from one arena, one camera and one lighting; the test set has 40 good and 102 bad photos, so the 95% recall of good ground is uncertain by about 7 points.
- Distance is open loop (time and pushes, no wheel sensor) and changes with the surface and load: 60 mm steps measured 60 to 75 mm on the rock arena.
- The route needs about 0.4 m of free floor at the end of every row for the S-curve (it may be outside the arena).
- `IGNORE_RC_MODE 1` in the firmware makes the Pi always in control (the radio switch is ignored); the power switch is the only emergency stop.
