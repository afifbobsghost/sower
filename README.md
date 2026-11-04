# S.O.W.E.R. reforestation truck (MTE301)

A truck that drives a grid of planting spots, looks at the ground at each spot, decides good or bad to plant and drops a seed on the
good ones.

Plan: a camera on a Raspberry Pi looks at the ground under the seed gate, a classifier says good or bad, an ESP32 drives the truck.

## Right now
There are no real photos of the arena yet, so `python/make_stand_in_photos.py` draws made-up ground (soil, rocks, debris, burnt
crust) to have something to train on.

```
pip install -r python/requirements.txt --break-system-packages
python python/make_stand_in_photos.py --out photos      # photos/{train,test}/{good,bad}
python python/train.py                                  # writes models/forest.txt and cpp/tests/golden_model.txt
```

- `python/features.py` turns a photo into 23 numbers (colour, roughness, edges, dark and washed-out pixels).
- `python/train.py` trains a random forest (60 trees) on those numbers and saves it as plain text so the Pi can read it without Python.
  It prints a table of what each `goodConfidence` (how sure the model must be before planting) would cost on the test photos.
- `cpp/tests/golden_model.txt` is a few test photos with their features and p_good, for checking the C++ version later.

## Ideas (not decided yet)
- ~~classifier: random forest, SVM or a tiny CNN~~ -> random forest, 60 trees (fast, and easy to run in C++ from a text file)
- drive with encoders? the truck has none, so time x speed and a gyro for direction
- ultrasonic sensor to stop at the end of a row?
- maybe let the Pi drive the motors directly instead of an ESP32 (but then timing is not reliable)
- planting pattern: rows back and forth, or a spiral
