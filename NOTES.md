# notes

## todo
- [x] stand-in photos until we can take real ones of the arena
- [x] features: colour, texture, dark and glare pixels
- [x] pick a classifier -> random forest, 60 trees, exported as text for the C++
- [x] C++ program for the Pi (OpenCV)
- [ ] truck firmware (XIAO ESP32-C3) -- first version done, not on the truck yet
- [x] simulator like the lab one
- [ ] serial link Pi <-> truck
- [ ] measure V_RUN on the floor

## wiring (XIAO ESP32-C3)
| pin | GPIO | what |
|---|---|---|
| D1 | 3 | ESC signal |
| D2 | 4 | steering servo |
| D3 | 5 | seed gate servo |
| D4 | 6 | MPU-6050 SDA |
| D5 | 7 | MPU-6050 SCL |
| - | 20, 10, 21 | radio CH1, CH2, CH3 (through dividers) |

## questions for the TA
- does the field size change on demo day?
- do we need to cite the lab simulator if we copy its structure? -> yes, cite the repo
