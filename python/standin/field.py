"""Ground-truth field generator (Stage 1A).

A Field holds two grids that only the simulator and the evaluation harness
may read:
  labels   - terrain class per cell (values from common.types.Label)
  traction - how well the wheels grip each cell (1.0 = no slip, lower = slip)

Everything is generated from a seed, so a given seed always gives the same
field. That is what makes experiments reproducible.
"""
import math
from dataclasses import dataclass

import cv2
import numpy as np
from scipy.ndimage import gaussian_filter

from standin.labels import Label


@dataclass
class Field:
    resolution_m: float
    origin: tuple                 # world (x, y) of the corner of cell [0, 0]
    labels: np.ndarray            # int8, shape (rows, cols)
    traction: np.ndarray          # float32, shape (rows, cols)

    @property
    def rows(self) -> int:
        return self.labels.shape[0]

    @property
    def cols(self) -> int:
        return self.labels.shape[1]

    @property
    def size_m(self) -> tuple:
        return (self.cols * self.resolution_m, self.rows * self.resolution_m)

    def cell_of(self, x: float, y: float) -> tuple:
        """World (x, y) -> (row, col). May be outside the grid."""
        c = math.floor((x - self.origin[0]) / self.resolution_m)
        r = math.floor((y - self.origin[1]) / self.resolution_m)
        return r, c

    def in_bounds(self, x: float, y: float) -> bool:
        r, c = self.cell_of(x, y)
        return 0 <= r < self.rows and 0 <= c < self.cols

    def label_at(self, x: float, y: float) -> int:
        r, c = self.cell_of(x, y)
        r = min(max(r, 0), self.rows - 1)
        c = min(max(c, 0), self.cols - 1)
        return int(self.labels[r, c])

    def traction_at(self, x: float, y: float) -> float:
        r, c = self.cell_of(x, y)
        r = min(max(r, 0), self.rows - 1)
        c = min(max(c, 0), self.cols - 1)
        return float(self.traction[r, c])


def _smooth_noise(rng, shape, sigma_cells):
    """Random smooth blobs, normalised to mean 0 and std 1."""
    n = gaussian_filter(rng.standard_normal(shape), sigma_cells, mode="reflect")
    return (n - n.mean()) / (n.std() + 1e-9)


def _disc(grid, x, y, radius_m, res, value=None, scale=None):
    """Paint (or scale) a filled circle on a grid, using a local window."""
    k = int(math.ceil(radius_m / res)) + 1
    rc, cc = int(y / res), int(x / res)
    r0, r1 = max(rc - k, 0), min(rc + k + 1, grid.shape[0])
    c0, c1 = max(cc - k, 0), min(cc + k + 1, grid.shape[1])
    if r0 >= r1 or c0 >= c1:
        return
    yy, xx = np.mgrid[r0:r1, c0:c1]
    mask = ((xx + 0.5) * res - x) ** 2 + ((yy + 0.5) * res - y) ** 2 <= radius_m ** 2
    window = grid[r0:r1, c0:c1]
    if value is not None:
        window[mask] = value
    if scale is not None:
        window[mask] = window[mask] * scale


def generate_field(cfg: dict, seed: int = None) -> Field:
    """Build a random field from the config. Same seed -> same field."""
    sim = cfg["sim"]
    fc = sim["field"]
    sc = sim["slip"]
    w, h = sim["field_size_m"]
    res = sim["grid_resolution_m"]
    rows, cols = int(round(h / res)), int(round(w / res))
    rng = np.random.default_rng(sim["seed"] if seed is None else seed)

    # --- terrain labels -------------------------------------------------
    labels = np.full((rows, cols), Label.VIABLE, np.int8)

    crust = _smooth_noise(rng, (rows, cols), fc["crust_scale_m"] / res)
    labels[crust > fc["crust_threshold"]] = Label.BURN_CRUST

    debris = _smooth_noise(rng, (rows, cols), fc["debris_scale_m"] / res)
    labels[debris > fc["debris_threshold"]] = Label.DEBRIS

    # explicit patches (the physical demo arena: a few deliberately placed patches of material).
    # Each patch is a union of three overlapping discs. No random numbers are drawn when the
    # counts are 0, so fields from the default config are unchanged.
    for label, count in ((Label.BURN_CRUST, fc.get("crust_patches", 0)),
                         (Label.DEBRIS, fc.get("debris_patches", 0))):
        for _ in range(count):
            r0 = rng.uniform(*fc["patch_radius_m"])
            x, y = rng.uniform(0, w), rng.uniform(0, h)
            for _k in range(3):
                _disc(labels, x + rng.uniform(-0.5, 0.5) * r0, y + rng.uniform(-0.5, 0.5) * r0,
                      r0 * rng.uniform(0.6, 1.0), res, value=label)

    for _ in range(rng.poisson(fc["rock_density_per_m2"] * w * h)):
        x, y = rng.uniform(0, w), rng.uniform(0, h)
        radius = rng.uniform(*fc["rock_radius_m"])
        _disc(labels, x, y, radius, res, value=Label.ROCK_ROOT)

    canvas = np.zeros((rows, cols), np.uint8)
    thickness = max(1, int(round(fc["root_width_m"] / res)))
    for _ in range(fc["root_count"]):
        x, y = rng.uniform(0, w), rng.uniform(0, h)
        length = rng.uniform(*fc["root_length_m"])
        ang = rng.uniform(0, 2 * math.pi)
        p0 = (int(x / res), int(y / res))
        p1 = (int((x + length * math.cos(ang)) / res),
              int((y + length * math.sin(ang)) / res))
        cv2.line(canvas, p0, p1, 1, thickness)
    labels[canvas > 0] = Label.ROCK_ROOT

    sx, sy, _ = sim["start_pose"]
    _disc(labels, sx, sy, fc["start_clear_radius_m"], res, value=Label.VIABLE)

    # --- traction map ---------------------------------------------------
    traction = sc["mean_traction"] + sc["spatial_variation"] * _smooth_noise(
        rng, (rows, cols), sc["spatial_scale_m"] / res)
    traction = traction.astype(np.float64)
    for _ in range(sc["mud_patch_count"]):
        x, y = rng.uniform(0, w), rng.uniform(0, h)
        radius = rng.uniform(*sc["mud_radius_m"])
        _disc(traction, x, y, radius, res, scale=sc["mud_traction"])
    traction = np.clip(traction, sc["min_traction"], 1.0).astype(np.float32)

    return Field(res, (0.0, 0.0), labels, traction)
