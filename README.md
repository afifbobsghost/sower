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

## Build and test on any Linux (or WSL2) computer
```
sudo apt install build-essential cmake libopencv-dev libsfml-dev python3-pip      # libsfml-dev is the same package the labs use
pip install -r python/requirements.txt --break-system-packages
python python/make_stand_in_photos.py --out photos      # only if photos/ is missing
python python/train.py                                  # writes models/forest.txt and cpp/tests/golden_model.txt  (add --kinds to train on rock/debris/burnt)
cd cpp && mkdir -p build && cd build && cmake .. && make -j4 && ctest --output-on-failure && cd ../..
python python/evaluate.py                               # honest accuracy numbers for the report
cpp/build/run_sim --seeds 12 13 14 --render out         # scores + pictures (make the folder `out` first)
cpp/build/run_sim --seeds 12 --window                   # watch it in two windows like the lab: p = pause, arrows = step, Esc = next
cpp/build/run_sim --seeds 12 --window 4                 # 4x speed
cpp/build/run_sim --seeds 12 --snapshot out/fig --spot 16   # save the windows as pictures after spot 16 (for the report)
python3 python/make_dashboard.py                       # one web page for the simulator results: out/dashboard.html (open in a browser)
g++ -std=c++17 -O1 -Ifirmware/tests/mock firmware/tests/test_truck.cpp -o /tmp/test_truck && /tmp/test_truck
```
Run everything from this folder (the tests look for `settings.txt`, `models/` and `photos/` here).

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
- The firmware has not run on the real truck; the PC harness checks the logic only.
- The stand-in photos are easy. Real accuracy is unknown until real photos are used for training and testing.
- Positions are estimated by time and the gyro (no encoders): without calibration the stops drift (`docs/results.md`, section 4).
- The route needs about 0.4 m of free space at the end of every row for the S-curve.
