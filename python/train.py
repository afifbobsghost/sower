import argparse
import sys
from pathlib import Path

import cv2
import numpy as np
from sklearn.ensemble import RandomForestClassifier

sys.path.insert(0, str(Path(__file__).resolve().parent))
from features import features, prepare

def add_noise(picture, sigma, rng):
    return np.clip(picture + rng.normal(0, sigma, picture.shape), 0, 255).astype(np.uint8)

def load_photos(folder, augment=False):
    table, labels, names = [], [], []
    rng = np.random.default_rng(0)

    for kind in ("good", "bad"):
        for path in sorted((Path(folder) / kind).glob("*.*")):
            picture = cv2.imread(str(path))
            if picture is None:
                continue

            copies = [picture]
            if augment:
                copies.append(add_noise(picture, rng.uniform(1, 8), rng))

            for copy in copies:
                table.append(features(prepare(copy)))
                labels.append(kind)
                names.append(f"{kind}/{path.name}")

    return np.array(table), np.array(labels), names

def save_forest(forest, path):
    with open(path, "w") as out:
        out.write(f"{len(forest.estimators_)} {forest.n_features_in_}\n")
        goodColumn = list(forest.classes_).index("good")

        for estimator in forest.estimators_:
            tree = estimator.tree_
            pGood = tree.value[:, 0, goodColumn] / tree.value[:, 0, :].sum(axis=1)
            out.write(f"{tree.node_count}\n")
            for n in range(tree.node_count):
                out.write(f"{tree.children_left[n]} {tree.children_right[n]} {tree.feature[n]} {float(tree.threshold[n])!r} {float(pGood[n])!r}\n")

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--photos", default="photos")
    parser.add_argument("--model", default="models/forest.txt")
    parser.add_argument("--trees", type=int, default=60)
    parser.add_argument("--golden", default="cpp/tests/golden_model.txt", help="numbers the C++ test checks against")
    args = parser.parse_args()

    table, labels, _ = load_photos(Path(args.photos) / "train", augment=True)
    testTable, testLabels, testNames = load_photos(Path(args.photos) / "test")
    print("train:", {k: int((labels == k).sum()) for k in sorted(set(labels))}, "   test:", {k: int((testLabels == k).sum()) for k in sorted(set(testLabels))})
    testGood = (testLabels == "good")

    forest = RandomForestClassifier(n_estimators=args.trees, random_state=0, n_jobs=-1).fit(table, labels)
    print(forest.feature_importances_)
    Path(args.model).parent.mkdir(parents=True, exist_ok=True)
    save_forest(forest, args.model)

    pGood = forest.predict_proba(testTable)[:, list(forest.classes_).index("good")]

    print("\nTest photos (never seen in training). 'bad called good' is a seed on bad ground, 'good called bad' is a lost spot")
    print("goodConfidence  accuracy  bad called good  good called bad")
    for t in (0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9):
        calledGood = pGood >= t
        accuracy = (calledGood == testGood).mean()
        print(f"     {t:.1f}          {100 * accuracy:5.1f}%       {100 * calledGood[~testGood].mean():5.1f}%          {100 * (~calledGood[testGood]).mean():5.1f}%")

    Path(args.golden).parent.mkdir(parents=True, exist_ok=True)
    picks = list(range(0, len(testLabels), max(1, len(testLabels) // 12)))[:12]
    with open(args.golden, "w") as out:
        for i in picks:
            out.write(f"{testNames[i]} {float(pGood[i])!r} " + " ".join(repr(float(v)) for v in testTable[i]) + "\n")

    print(f"\nwrote {args.model} ({len(forest.estimators_)} trees) and {args.golden}")

if __name__ == "__main__":
    main()
