# Results

**Update, 30 Nov 2026: the model numbers below are from the real photos (709 taken with the truck's camera, 567 train, 142 test).**

| | stand-in photos | real photos |
|---|---|---|
| test photos | 480 | 142 (40 good, 102 bad) |
| accuracy at 0.7 | 99.0% | 98.6% |
| seeds on bad ground | 0.8% | 0.0% |
| good spots lost | 1.2% | 5.0% |
| 5-fold cross-validation | 99.5% | 95.2% |
| simulator, 40 fields: map correct | 96.25% | 96.4% (608 planted, 0 on bad ground, 40 lost) |

Real photos, threshold table (`python python/train.py`): 0.3: 96.5% / 4.9% bad called good / 0.0% lost; 0.5: 100.0% / 0 / 0; 0.6: 99.3% / 0 / 2.5%; **0.7: 98.6% / 0 / 5.0%**; 0.9: 97.9% / 0 / 7.5%.
Camera noise 2, 4, 8 on the real test photos: no change (98.6%, 0% bad called good, 5% lost). Top features: roughness/brightness^2 (18.8%), roughness (14.4%), texture strength (13.1%), log(B/G) std (10.8%).
Photos per spot (60 fields, 1680 spots): all four options planted 880, 0 on bad ground, 48 lost, 97.1% correct, so the retake band has no measurable effect on real photos.

**Real truck:** the first row (7 spots) ran with correct plant and skip decisions. The row change did not complete. See the report, section Tests on the real truck. Values found: ESC 1690/1310 us, pushes of about 100 to 150 ms, distance scale 0.55, 60 mm steps measured 60 to 75 mm.

The sections below are the original stand-in results, kept for comparison.

# Results (all measured on this project's tests; stand-in photos until real photos exist)

## 1. The model (python/train.py), on 480 test photos from fields it never saw

Train: 640 good + 640 bad photos. A spot is "good" if nothing hazardous is in the 5 cm square under the seed gate.

| goodConfidence | accuracy | bad called good (seed on bad ground) | good called bad (lost spot) |
|---|---|---|---|
| 0.3 to 0.4 | 99.2% | 1.7% | 0.0% |
| 0.5 to 0.6 | 99.0% | 1.2% | 0.8% |
| **0.7 (used)** | 99.0% | 0.8% | 1.2% |
| 0.8 | 98.3% | 0.4% | 2.9% |
| 0.9 | 96.0% | 0.4% | 7.5% |

**Two classes or four?** `python python/train.py --kinds` trains on the kind of ground (good / rock / debris / burnt, read from the file
names) and still uses only P(good). On the first stand-in set it was no better (99.0% vs 99.2% at 0.7, within 1-3 photos of the two-class
result), so two classes is the default. Try `--kinds` again with real photos.

**Camera noise (a finding).** A forest trained only on clean pictures failed on noisy ones: in the simulator with grey-level noise 4 added,
about 1000 of 3100 good spots were called bad. Features such as roughness, edge fraction and hue spread react strongly to noise.
`train.py` now adds a noisy copy of every training photo; accuracy on noise-4 test photos is 97.3% (seeds on bad ground 0.4%).
Noise still costs lost spots (5% at noise 4, 18% at noise 8): real photos from the real camera in the real lighting are the proper fix.

Raising the threshold trades lost planting spots for fewer seeds on bad ground. **The stand-in photos are drawn by a program and are
easier than real ground. These numbers say the pipeline works; they do not predict accuracy on the real arena.** Retrain on real photos
and choose `goodConfidence` again from the same table (`python python/train.py` prints it).

## 2. C++ matches Python (`ctest`: test_classifier)
The 23 features agree to 1e-15 and `p_good` is identical on the 12 golden test photos, so the model trained in Python behaves the
same on the Pi.

## 3. The simulator (`build/run_sim --seeds 100 ... 139`, 40 random fields, 28 spots each, camera noise 4)
Results are in the last line printed by `run_sim`; they move with the fields and the photos. The sections below use 200 fields (seeds 300-499, 5600 spots, 2479 bad).

**More than one photo per spot.** The truck stands still, so repeated photos are the same picture plus camera noise (`cameraNoise`).

| photos per spot / extra photos if unsure | seeds on bad ground | good spots lost | map correct |
|---|---|---|---|
| 1 / 0 (one photo) | 15 | 161 | 96.9% |
| 3 / 0 (always average 3) | 14 | 172 | 96.7% |
| 1 / 3 (retake only when 0.4 <= p_good < 0.7) **(default)** | 15 | 145 | 97.1% |
| 3 / 3 | 15 | 162 | 96.8% |
| camera noise 8: 1 / 0 | 14 | 496 | 90.9% |
| camera noise 8: 3 / 3 | 15 | 500 | 90.8% |

Reading: averaging photos of an unchanged scene **does not measurably help**; the differences are within the noise between runs. The
mistakes come from photos the model finds ambiguous, and taking the same picture again repeats the same mistake. (An earlier version of
the simulator drew a different random photo for each look; that gave 0 mistakes in 5600 spots, but it was unrealistic: independent
photos are not what a stationary camera sees.) The retake band stays as a cheap option: it costs extra time only at doubtful spots and
may help when the real camera flickers or the truck rocks. Set `photosPerSpot 1` and `extraPhotos 0` to switch it off.

## 4. The firmware, on a pretend truck (firmware/tests/test_truck)
The real `.ino` is compiled on the PC against a mock Arduino and a simulated truck (bicycle model, lagged speed, gyro with bias).
One full 7 x 4 mission; the worst distance between where the truck stopped and where the spot should be:

| pretend truck error vs. what the firmware assumes | worst position error | worst heading error |
|---|---|---|
| none | 17 mm | 0.8 deg |
| speed 3% low, steering centre 0.3 deg off, lock 98% (**after calibration**) | 16 mm | 1.1 deg |
| speed 3% low, centre 0.5 deg, lock 96% | 25 mm | 1.4 deg |
| speed 3% low, centre 1.0 deg, lock 96% | 64 mm | 2.6 deg |
| speed 7% low, centre 1.0 deg, lock 96% | 54 mm | 2.5 deg |
| speed 10% low, centre 2.0 deg, lock 90% | 123 mm | 4.6 deg |

Reading: with no encoders the position is estimated by time, so **calibrating the speed (`GO 1000`) and the steering centre
(`STEER 0`) is what keeps the spots on the grid**. Uncalibrated, the stops drift by more than the 60 mm spot spacing.

## 5. Evaluation (python/evaluate.py, saved in docs/evaluation.txt)
5-fold cross-validation 99.5% on the training photos (optimistic: photos of the same ground fall in different folds); confusion matrix on
the test photos at 0.7: 237 good planted, 3 good skipped, 2 bad planted, 238 bad skipped. The forest relies most on hue spread (28%),
roughness (15%), the blue/green ratio (11%) and mean hue (7%).

## 6. What has NOT been tested
- The firmware has never run on the real ESP32 or truck. The harness checks the logic, not the pins, signs, ESC or servo behaviour.
- Real photos: pending (partner collects them with `python/capture_photos.py`).
- The USB serial link to a real ESP32 (tested only against a fake truck on a pseudo-terminal).
