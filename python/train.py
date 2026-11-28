# Trains good or bad forest on photos/train, tests on photos/test, saves for Pi. p_good is share of trees voting good
#usage, python python/train.py (writes models/forest.txt)
import argparse
import sys
from pathlib import Path

import cv2
import numpy as np
from sklearn.ensemble import RandomForestClassifier

sys.path.insert(0, str(Path(__file__).resolve().parent))
from features import features, prepare #noqa: E402


def add_noise(picture, sigma, rng):
    #camera noise, random grey-level change per pixel, sigma is the strength
    return np.clip(picture + rng.normal(0, sigma, picture.shape), 0, 255).astype(np.uint8) #normal(0, sigma) is Gaussian noise which is a bell curve added to every pixel, clip keeps 0 to 255, uint8 is a normal picture


def load_photos(folder, kinds, augment=False, noise=0.0):
    #photos/<split>/good and /bad to features, labels, file names
    #label is the word before the first _ in the file name like good or rock or debris or burnt if kinds is on, else good or bad
    #Pi only uses p_good
    #augment adds noisy copy of every photo so noise does not change the answer
    #noise adds camera noise to every photo, used for the test
    table, labels, names = [], [], []
    rng = np.random.default_rng(0) #random generator with fixed seed 0, same noise every run so results can be repeated

    for kind in ("good", "bad"):
        for path in sorted((Path(folder) / kind).glob("*.*")):
            picture = cv2.imread(str(path))
            if picture is None:
                continue
            if noise > 0:
                picture = add_noise(picture, noise, rng)

            copies = [picture]
            if augment:
                copies.append(add_noise(picture, rng.uniform(1, 8), rng)) #extra copy with random noise strength 1 to 8, data augmentation, model learns noise does not change the answer

            for copy in copies:
                table.append(features(prepare(copy))) #one row of 23 numbers per photo
                if kinds:
                    labels.append(path.name.split("_")[0])
                else:
                    labels.append(kind)
                names.append(f"{kind}/{path.name}")

    return np.array(table), np.array(labels), names


def save_forest(forest, path):
    #plain text, first line trees and features, then per tree node count and a line per node
    #left right feature threshold p_good, left is -1 for a leaf
    with open(path, "w") as out:
        out.write(f"{len(forest.estimators_)} {forest.n_features_in_}\n")
        goodColumn = list(forest.classes_).index("good")

        for estimator in forest.estimators_:
            tree = estimator.tree_
            #scikit-learn keeps training sample counts at each node, p_good is good samples divided by all samples that reached the node
            #the C++ reads this number at the leaf
            pGood = tree.value[:, 0, goodColumn] / tree.value[:, 0, :].sum(axis=1)
            out.write(f"{tree.node_count}\n")
            for n in range(tree.node_count):
                out.write(f"{tree.children_left[n]} {tree.children_right[n]} {tree.feature[n]} {float(tree.threshold[n])!r} {float(pGood[n])!r}\n") #!r prints full precision so C++ gets the exact number, children_left is -1 at a leaf


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--photos", default="photos")
    parser.add_argument("--model", default="models/forest.txt")
    parser.add_argument("--kinds", action="store_true", help="train on the kinds of bad ground (rock, debris, burnt) from the file names")
    parser.add_argument("--trees", type=int, default=60)
    parser.add_argument("--golden", default="cpp/tests/golden_model.txt", help="numbers the C++ test checks against")
    args = parser.parse_args()

    table, labels, _ = load_photos(Path(args.photos) / "train", args.kinds, augment=True)
    testTable, testLabels, testNames = load_photos(Path(args.photos) / "test", args.kinds)
    print("train:", {k: int((labels == k).sum()) for k in sorted(set(labels))}, "   test:", {k: int((testLabels == k).sum()) for k in sorted(set(testLabels))})
    testGood = (testLabels == "good")

    #random forest, each of the trees trains on a random sample of photos and random features, so trees differ
    #random_state=0 fixes the randomness, n_jobs=-1 uses all cpu cores
    forest = RandomForestClassifier(n_estimators=args.trees, random_state=0, n_jobs=-1).fit(table, labels)
    Path(args.model).parent.mkdir(parents=True, exist_ok=True)
    save_forest(forest, args.model)

    pGood = forest.predict_proba(testTable)[:, list(forest.classes_).index("good")] #predict_proba gives share of trees voting for each class, column picked is good

    #cost of each goodConfidence
    print("\nTest photos (never seen in training). 'bad called good' is a seed on bad ground, 'good called bad' is a lost spot")
    print("goodConfidence  accuracy  bad called good  good called bad")
    for t in (0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9):
        calledGood = pGood >= t
        accuracy = (calledGood == testGood).mean() #True counts as 1, so mean of True/False is the share correct
        print(f"     {t:.1f}          {100 * accuracy:5.1f}%       {100 * calledGood[~testGood].mean():5.1f}%          {100 * (~calledGood[testGood]).mean():5.1f}%")

    #if file names give bad kind, show which kinds fool the model
    kindsOfBad = sorted({n.split("/")[1].split("_")[0] for n in testNames if n.startswith("bad")})
    if len(set(testLabels)) > 2 or any(k != "bad" for k in kindsOfBad):
        print("\nBad test photos called good at 0.7, by kind of ground (needs file names like rock_0001.jpg):")
        for kind in kindsOfBad:
            rows = [i for i, n in enumerate(testNames) if n.startswith("bad/" + kind + "_")]
            print(f"  {kind:8s} {len(rows):4d} photos, {100 * (pGood[rows] >= 0.7).mean():4.1f}% called good")

    #test photos with features and answer for the C++ test, the Pi must match
    Path(args.golden).parent.mkdir(parents=True, exist_ok=True)
    picks = list(range(0, len(testLabels), max(1, len(testLabels) // 12)))[:12] #about 12 photos spread evenly through the test set
    with open(args.golden, "w") as out:
        for i in picks:
            out.write(f"{testNames[i]} {float(pGood[i])!r} " + " ".join(repr(float(v)) for v in testTable[i]) + "\n")

    print(f"\nwrote {args.model} ({len(forest.estimators_)} trees) and {args.golden}")


if __name__ == "__main__":
    main()
