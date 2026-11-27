import argparse
import sys
from pathlib import Path

import numpy as np
from sklearn.ensemble import RandomForestClassifier
from sklearn.model_selection import StratifiedKFold, cross_val_predict

sys.path.insert(0, str(Path(__file__).resolve().parent))
from features import FEATURE_NAMES
from train import load_photos

parser = argparse.ArgumentParser()
parser.add_argument("--photos", default="photos")
parser.add_argument("--threshold", type=float, default=0.7)
parser.add_argument("--trees", type=int, default=60)
args = parser.parse_args()

table, labels, _ = load_photos(Path(args.photos) / "train", False)
augTable, augLabels, _ = load_photos(Path(args.photos) / "train", False, augment=True)
testTable, testLabels, _ = load_photos(Path(args.photos) / "test", False)

def make_forest():
    return RandomForestClassifier(n_estimators=args.trees, random_state=0, n_jobs=-1)

folds = StratifiedKFold(5, shuffle=True, random_state=0)
pCv = cross_val_predict(make_forest(), table, labels, cv=folds, method="predict_proba")[:, 1]
goodCv = labels == "good"
accuracies = [((pCv >= args.threshold) == goodCv)[test].mean() for _, test in folds.split(table, labels)]
print(f"1. 5-fold cross-validation on {len(labels)} training photos at threshold {args.threshold}: "
      f"accuracy {100 * np.mean(accuracies):.1f}% (folds {', '.join(f'{100 * a:.1f}' for a in accuracies)})")

forest = make_forest().fit(augTable, augLabels)
calledGood = forest.predict_proba(testTable)[:, 1] >= args.threshold
testGood = testLabels == "good"
plantedGood = (calledGood & testGood).sum()
skippedGood = (~calledGood & testGood).sum()
plantedBad = (calledGood & ~testGood).sum()
skippedBad = (~calledGood & ~testGood).sum()
print(f"\n2. Test photos ({len(testLabels)}, never seen in training), threshold {args.threshold}")
print("                      model: plant   model: skip")
print(f"   really good        {plantedGood:8d}       {skippedGood:8d}      (skip = lost planting spot)")
print(f"   really bad         {plantedBad:8d}       {skippedBad:8d}      (plant = seed on bad ground)")
print(f"   accuracy {100 * (plantedGood + skippedBad) / len(testLabels):.1f}%   precision of 'plant' {100 * plantedGood / max(1, plantedGood + plantedBad):.1f}%   recall of good ground {100 * plantedGood / max(1, plantedGood + skippedGood):.1f}%")

print("\n   Same test photos with camera noise added (sigma in grey levels), does the answer survive a noisy camera?")
for sigma in (2, 4, 8):
    noisyTable, noisyLabels, _ = load_photos(Path(args.photos) / "test", False, noise=sigma)
    noisyGood = forest.predict_proba(noisyTable)[:, 1] >= args.threshold
    isGood = noisyLabels == "good"
    print(f"   noise {sigma}: accuracy {100 * (noisyGood == isGood).mean():.1f}%   seeds on bad ground {100 * noisyGood[~isGood].mean():.1f}%   lost good spots {100 * (~noisyGood[isGood]).mean():.1f}%")

print("\n3. Feature importance (share of the forest's decisions, top 8 of 23)")
order = np.argsort(forest.feature_importances_)[::-1][:8]
for i in order:
    print(f"   {100 * forest.feature_importances_[i]:5.1f}%  {FEATURE_NAMES[i]}")
