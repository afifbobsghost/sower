# Takes ground photos for training, run on Pi, camera aimed at ground under gate, keep 20% for photos/test
#usage, python python/capture_photos.py --camera 0 --out photos/train
#keys, click the picture window first, 1 good, 2 rock, 3 debris, 4 burnt, 5 other bad, q quit
import argparse
import time
from pathlib import Path

import cv2

KEYS = {ord("1"): ("good", "good"), ord("2"): ("bad", "rock"), ord("3"): ("bad", "debris"),
        ord("4"): ("bad", "burnt"), ord("5"): ("bad", "other")}

ap = argparse.ArgumentParser()
ap.add_argument("--camera", type=int, default=0)
ap.add_argument("--out", default="photos/train")
args = ap.parse_args()

camera = cv2.VideoCapture(args.camera)
if not camera.isOpened():
    raise SystemExit("cannot open the camera")
for folder in ("good", "bad"):
    Path(args.out, folder).mkdir(parents=True, exist_ok=True)

saved = {"good": 0, "bad": 0}
while True:
    ok, frame = camera.read()
    if not ok:
        break
    h, w = frame.shape[:2]
    side = min(h, w)
    square = frame[(h - side) // 2:(h + side) // 2, (w - side) // 2:(w + side) // 2]       #same centre square as Pi
    shown = square.copy()
    #draws the help text on the picture
    cv2.putText(shown, f"good {saved['good']}  bad {saved['bad']}   1 good  2 rock  3 debris  4 burnt  5 other  q quit",
                (6, 18), cv2.FONT_HERSHEY_SIMPLEX, 0.45, (0, 255, 255), 1)
    cv2.imshow("capture", shown)
    key = cv2.waitKey(30) & 0xFF #waits 30 ms for a key, & 0xFF keeps only the key code because some systems add extra bits
    if key == ord("q"):
        break
    if key in KEYS:
        label, kind = KEYS[key]
        path = Path(args.out, label, f"{kind}_{int(time.time() * 1000)}.jpg")
        cv2.imwrite(str(path), square)
        saved[label] += 1
camera.release()
cv2.destroyAllWindows()
print(f"saved {saved['good']} good and {saved['bad']} bad photos in {args.out}")
