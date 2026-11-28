import argparse
import shutil
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("--raw", default="photos_raw")
parser.add_argument("--out", default="photos")
parser.add_argument("--testShare", type=float, default=0.2)
args = parser.parse_args()

for kind in ("viable", "rock", "debris", "crust"):
    folder = Path(args.raw) / kind
    if not folder.exists():
        continue
    files = sorted(f for f in folder.glob("*.jpg") if not f.name.startswith("._"))
    if not files:
        continue
    numTest = max(1, round(len(files) * args.testShare))
    group = "good" if kind == "viable" else "bad"
    for i, f in enumerate(files):
        split = "test" if i >= len(files) - numTest else "train"
        name = f.name.replace("viable", "good")
        target = Path(args.out) / split / group
        target.mkdir(parents=True, exist_ok=True)
        shutil.copy(f, target / name)
    print(kind, len(files) - numTest, "train", numTest, "test")
