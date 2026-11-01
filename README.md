# S.O.W.E.R. reforestation truck (MTE301)

A truck that drives a grid of planting spots, looks at the ground at each spot, decides good or bad to plant and drops a seed on the
good ones.

Plan: a camera on a Raspberry Pi looks at the ground under the seed gate, a classifier says good or bad, an ESP32 drives the truck.

## Right now
There are no real photos of the arena yet, so `python/make_stand_in_photos.py` draws made-up ground (soil, rocks, debris, burnt
crust) to have something to train on.

```
pip install -r python/requirements.txt --break-system-packages
python python/make_stand_in_photos.py --out photos
```

`python/features.py` turns a photo into 23 numbers (colour, roughness, edges, dark and washed-out pixels) for the classifier.

## Ideas (not decided yet)
- classifier: random forest on the 23 features, or an SVM, or a tiny CNN (probably too slow on the Pi 4 without a GPU)
- drive with encoders? the truck has none, so time x speed and a gyro for direction
- ultrasonic sensor to stop at the end of a row?
- maybe let the Pi drive the motors directly instead of an ESP32 (but then timing is not reliable)
- planting pattern: rows back and forth, or a spiral
