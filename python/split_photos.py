# Splits the raw photo folders into photos/train and photos/test, the last 20% of each kind (by photo number) goes to test
#usage, python python/split_photos.py --raw photos_raw --out photos
#raw folders are viable for good ground, rock, debris, crust and ice, files are named like rock_0001.jpg in the order they were taken
import argparse
import shutil
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("--raw", default="photos_raw")
parser.add_argument("--out", default="photos")
parser.add_argument("--testShare", type=float, default=0.2)
args = parser.parse_args()

for kind in ("viable", "rock", "debris", "crust", "ice"):
    folder = Path(args.raw) / kind
    if not folder.exists():
        continue
    files = sorted(f for f in folder.glob("*.jpg") if not f.name.startswith("._")) #._ files are junk from macOS zips
    if not files:
        continue
    numTest = max(1, round(len(files) * args.testShare))
    group = "good" if kind == "viable" else "bad"
    for i, f in enumerate(files):
        split = "test" if i >= len(files) - numTest else "train"
        name = f.name.replace("viable", "good") #the kind is the word before the first _
        target = Path(args.out) / split / group
        target.mkdir(parents=True, exist_ok=True)
        shutil.copy(f, target / name)
    print(kind, len(files) - numTest, "train", numTest, "test")
