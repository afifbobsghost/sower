# Stand-in photos of made-up fields until real photos exist, delete script and standin folder after. Test photos from different fields than training
#usage, python python/make_stand_in_photos.py --out photos
import argparse
import math
import sys
from pathlib import Path

import cv2
import numpy as np
import yaml

sys.path.insert(0, str(Path(__file__).resolve().parent))
from features import CROP_PX, PICTURE_PX          # noqa: E402
from standin.camera import Camera                  # noqa: E402
from standin.field import generate_field           # noqa: E402
from standin.labels import Label, Pose             # noqa: E402

HERE = Path(__file__).resolve().parent
CONDITIONS = [{}, {"glare": False, "shadow": False}, {"glare": True, "glare_prob": 1.0},
              {"shadow": True, "force_shadow_visible": True}]       #normal, clean, glare, shadow


def make_photos(cfg, field_seed, per_class, rng):
    field = generate_field(cfg, seed=field_seed)
    cam = Camera(cfg, field, np.random.default_rng(int(rng.integers(2 ** 31))), seed=field_seed)
    cam_x = cfg["sim"]["camera"]["camera_x_m"]
    lo = (PICTURE_PX - CROP_PX) // 2
    photos = {"good": [], "bad": []}               #(image, kind of ground)
    hazard_cells = np.argwhere(field.labels != Label.VIABLE)
    soil_cells = np.argwhere(field.labels == Label.VIABLE)
    for kind, cells in (("good", soil_cells), ("bad", hazard_cells)):
        tries = 0
        while len(photos[kind]) < per_class and tries < per_class * 100 and len(cells):
            tries += 1
            r, c = cells[rng.integers(len(cells))]
            x, y = (c + 0.5) * field.resolution_m, (r + 0.5) * field.resolution_m
            theta = rng.uniform(-math.pi, math.pi)
            pose = Pose(x - cam_x * math.cos(theta), y - cam_x * math.sin(theta), theta)
            ov = dict(CONDITIONS[rng.integers(len(CONDITIONS))])
            if ov.pop("force_shadow_visible", False):
                ov["sun_azimuth_deg"] = math.degrees(theta + math.pi + rng.uniform(-1.0, 1.0))
            image, info = cam.render(pose, 0.0, rng.uniform(0.0, 0.3), ov)       #truck standing still
            hazard_share = (info["labels"][lo:lo + CROP_PX, lo:lo + CROP_PX] != Label.VIABLE).mean()
            if kind == "good" and hazard_share > 0.0:
                continue                                  #clear photo of good ground only
            if kind == "bad" and hazard_share < 0.02:
                continue                                  #hazard must be under gate
            crop = info["labels"][lo:lo + CROP_PX, lo:lo + CROP_PX]
            names = {Label.DEBRIS: "debris", Label.ROCK_ROOT: "rock", Label.BURN_CRUST: "burnt"}
            hazards = [(int((crop == lab).sum()), name) for lab, name in names.items()]
            photos[kind].append((image, "good" if kind == "good" else max(hazards)[1]))     #kind is hazard covering most
    return photos


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="photos")
    ap.add_argument("--train-fields", type=int, default=16)
    ap.add_argument("--test-fields", type=int, default=6)
    ap.add_argument("--per-class", type=int, default=40, help="photos per class per field")
    args = ap.parse_args()
    cfg = yaml.safe_load(open(HERE / "standin" / "stand_in.yaml"))
    for split, seeds in (("train", range(100, 100 + args.train_fields)), ("test", range(500, 500 + args.test_fields))):
        for kind in ("good", "bad"):
            (Path(args.out) / split / kind).mkdir(parents=True, exist_ok=True)
        counts = {"good": 0, "bad": 0}
        for seed in seeds:
            photos = make_photos(cfg, seed, args.per_class, np.random.default_rng(seed))
            for kind, images in photos.items():
                for image, what in images:
                    counts[kind] += 1
                    cv2.imwrite(str(Path(args.out) / split / kind / f"{what}_{counts[kind]:04d}.png"), image)
        print(f"{split}: {counts['good']} good, {counts['bad']} bad")


if __name__ == "__main__":
    main()
