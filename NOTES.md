# notes

## todo
- [x] stand-in photos until we can take real ones of the arena
- [x] features: colour, texture, dark and glare pixels
- [x] pick a classifier -> random forest, 60 trees, exported as text for the C++
- [x] C++ program for the Pi (OpenCV)
- [x] truck firmware (XIAO ESP32-C3)
- [x] simulator like the lab one
- [x] serial link Pi <-> truck
- [x] measure V_RUN on the floor (0.323 fwd, 0.358 rev)
- [ ] REAL PHOTOS this weekend (capture_photos.py), then retrain
- [ ] evaluation numbers for the report
- [ ] comments everywhere before submitting!!

## wiring (XIAO ESP32-C3)
| pin | GPIO | what |
|---|---|---|
| D1 | 3 | ESC signal |
| D2 | 4 | steering servo |
| D3 | 5 | seed gate servo |
| D4 | 6 | MPU-6050 SDA |
| D5 | 7 | MPU-6050 SCL |
| - | 20, 10, 21 | radio CH1, CH2, CH3 (through dividers) |

## camera noise
clean-trained forest called ~1/3 of good spots bad once the sim adds noise 4 -> train with a noisy copy of every photo
