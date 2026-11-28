"""Camera renderer (Stage 1C).

Draws what a downward-facing camera would see, from the ground-truth field:

  1. For every pixel, work out which spot on the ground it looks at. A tilt
     (pitch/roll from vibration) changes this mapping, which gives the
     perspective distortion.
  2. Look up the terrain class at that spot.
  3. Paint a procedural texture for that class. Textures are anchored to
     WORLD coordinates, so the same spot looks the same from any frame.
  4. Apply the three degradations from the project challenges:
       - motion blur + camera vibration (blur and tilt)
       - glare (bright washed-out blob)
       - a hard-edged shadow cast by the rover
  5. Add sensor noise.

The renderer also returns the true label of every pixel. That is the
supervised label for training the classifier in Stage 2.
"""
import math

import cv2
import numpy as np

from standin.labels import Label

# BGR base colours
SOIL = np.array([62, 112, 152], np.float32)
DEBRIS = np.array([38, 38, 42], np.float32)
ROCK = np.array([150, 150, 152], np.float32)
CRUST = np.array([48, 62, 112], np.float32)


# --------------------------------------------------------------------------
# World-anchored value noise (deterministic function of position)
# --------------------------------------------------------------------------
def _hash01(ix, iy, seed):
    h = (ix * 374761393 + iy * 668265263 + seed * 1442695041) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    h = h ^ (h >> 16)
    return (h & 0xFFFFFF) / float(0x1000000)


def value_noise(x, y, freq, seed):
    """Smooth noise in [0, 1]. freq = features per metre."""
    xs, ys = x * freq, y * freq
    x0, y0 = np.floor(xs), np.floor(ys)
    fx, fy = xs - x0, ys - y0
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    x0, y0 = x0.astype(np.int64), y0.astype(np.int64)
    n00, n10 = _hash01(x0, y0, seed), _hash01(x0 + 1, y0, seed)
    n01, n11 = _hash01(x0, y0 + 1, seed), _hash01(x0 + 1, y0 + 1, seed)
    return (n00 * (1 - fx) + n10 * fx) * (1 - fy) + (n01 * (1 - fx) + n11 * fx) * fy


def fbm(x, y, freq, octaves, seed):
    total, amp, norm = 0.0, 1.0, 0.0
    for o in range(octaves):
        total = total + amp * value_noise(x, y, freq * (2 ** o), seed + 101 * o)
        norm += amp
        amp *= 0.5
    return total / norm


# --------------------------------------------------------------------------
def _line_kernel(length_px: float, angle_rad: float):
    n = int(round(length_px))
    if n < 2:
        return None
    n += (n % 2 == 0)
    k = np.zeros((n, n), np.float32)
    c = n // 2
    dx, dy = math.cos(angle_rad) * c, math.sin(angle_rad) * c
    cv2.line(k, (int(round(c - dx)), int(round(c - dy))),
             (int(round(c + dx)), int(round(c + dy))), 1.0, 1)
    return k / k.sum()


class Camera:
    def __init__(self, cfg: dict, field, rng: np.random.Generator, seed: int = 0):
        self.c = cfg["sim"]["camera"]
        self.field = field
        self.rng = rng
        self.seed = int(seed) % 100000
        n = self.n = self.c["image_size_px"]
        u = (np.arange(n) + 0.5) / n * 2 - 1          # columns, right = +
        v = 1 - (np.arange(n) + 0.5) / n * 2          # rows, forward (up) = +
        self.U, self.V = np.meshgrid(u, v)
        self.px_grid_x, self.px_grid_y = np.meshgrid(np.arange(n), np.arange(n))
        az = self.c.get("sun_azimuth_deg")
        self.sun_az = math.radians(az) if az is not None else rng.uniform(0, 2 * math.pi)

    # ---- geometry --------------------------------------------------------
    def _ground_points(self, pitch, roll):
        """Body-frame ground coordinates (gx forward, gy left) seen by each pixel."""
        c = self.c
        t = (c["footprint_m"] / 2) / c["height_m"]
        d = np.stack([self.V * t, -self.U * t, -np.ones_like(self.U)], axis=-1)
        cp, sp, cr, sr = math.cos(pitch), math.sin(pitch), math.cos(roll), math.sin(roll)
        Rx = np.array([[1, 0, 0], [0, cr, -sr], [0, sr, cr]])
        Ry = np.array([[cp, 0, sp], [0, 1, 0], [-sp, 0, cp]])
        d = d @ (Ry @ Rx).T
        dz = np.minimum(d[..., 2], -0.05)
        lam = c["height_m"] / (-dz)
        return c["camera_x_m"] + lam * d[..., 0], lam * d[..., 1]

    def _world_and_labels(self, pose, gx, gy, c=None):
        """World coordinates of every pixel, and the terrain label under it. The label lookup
        is slightly warped so class boundaries look organic."""
        c = self.c if c is None else c
        ct, st = math.cos(pose.theta), math.sin(pose.theta)
        wx = pose.x + gx * ct - gy * st
        wy = pose.y + gx * st + gy * ct
        wa, sc = c["warp_amp_m"], c.get("texture_scale", 1.0)
        wxw = wx + wa * (2 * value_noise(wx, wy, 6 * sc, self.seed + 11) - 1)
        wyw = wy + wa * (2 * value_noise(wx, wy, 6 * sc, self.seed + 12) - 1)
        f = self.field
        rr = np.clip(np.floor((wyw - f.origin[1]) / f.resolution_m).astype(int), 0, f.rows - 1)
        cc = np.clip(np.floor((wxw - f.origin[0]) / f.resolution_m).astype(int), 0, f.cols - 1)
        return wx, wy, f.labels[rr, cc]

    def labels_only(self, pose):
        """True label of every pixel for an untilted view, WITHOUT painting textures.
        About 8x cheaper than render(); used to pre-screen training samples."""
        gx, gy = self._ground_points(0.0, 0.0)
        return self._world_and_labels(pose, gx, gy)[2]

    # ---- textures --------------------------------------------------------
    def _texture(self, label, wx, wy):
        s, ov = self.seed, self.c["class_overlap"]
        sc = self.c.get("texture_scale", 1.0)      # >1 when the camera sees a smaller area
        grain = fbm(wx, wy, 70 * sc, 2, s + 1)
        mid = fbm(wx, wy, 9 * sc, 3, s + 2)
        n = self.n
        if label == Label.VIABLE:
            m = 0.5 * ov * np.clip((value_noise(wx, wy, 0.7 * sc, s + 21) - 0.4) * 2.5, 0, 1)
            base = (1 - m)[..., None] * SOIL + m[..., None] * CRUST
            lum = 1 + 0.5 * (grain - 0.5) + 0.6 * (mid - 0.5)
            img = base * lum[..., None]
            peb = value_noise(wx, wy, 45 * sc, s + 3) > 0.82
            img[peb] = img[peb] * 0.6 + 0.4 * 170
        elif label == Label.DEBRIS:
            m = 0.5 * ov * np.clip((value_noise(wx, wy, 0.9 * sc, s + 22) - 0.4) * 2.5, 0, 1)
            base = (1 - m)[..., None] * DEBRIS + m[..., None] * ROCK
            lum = 1 + 1.0 * (grain - 0.5) + 0.8 * (mid - 0.5)
            img = base * lum[..., None]
            ash = value_noise(wx, wy, 35 * sc, s + 4) > 0.8
            img[ash] = img[ash] * 0.4 + 0.6 * 140
        elif label == Label.ROCK_ROOT:
            lum = 1 + 0.9 * (mid - 0.5) + 0.5 * (grain - 0.5)
            img = ROCK * lum[..., None]
        elif label == Label.BURN_CRUST:
            lum = 1 + 0.5 * (mid - 0.5) + 0.5 * (grain - 0.5)
            img = CRUST * lum[..., None]
            cracks = np.abs(fbm(wx, wy, 14 * sc, 2, s + 5) - 0.5) < 0.035
            img[cracks] *= 0.35
        else:
            img = np.full((n, n, 3), 110.0, np.float32)
        return img.astype(np.float32)

    # ---- main entry point ------------------------------------------------
    def render(self, pose, v_ground=0.0, vibration=0.0, overrides=None):
        """Return (BGR uint8 image, info dict). `overrides` can switch the
        degradations on/off for one call, e.g. {"glare": True, "shadow": False}."""
        c = {**self.c, **(overrides or {})}
        rng, n = self.rng, self.n

        # 1. tilt from vibration, then ground points under every pixel
        if c["vibration"]:
            sig = math.radians(c["tilt_gain_deg"]) * vibration
            pitch, roll = rng.normal(0.0, sig, 2) if sig > 0 else (0.0, 0.0)
        else:
            pitch = roll = 0.0
        gx, gy = self._ground_points(pitch, roll)
        wx, wy, labels = self._world_and_labels(pose, gx, gy, c)
        sc = c.get("texture_scale", 1.0)

        # 3. texture per class + slowly varying illumination
        img = np.zeros((n, n, 3), np.float32)
        for lab in np.unique(labels):
            mask = labels == lab
            img[mask] = self._texture(int(lab), wx, wy)[mask]
        iv = c["illumination_variation"]
        img *= (1 + iv * (2 * value_noise(wx, wy, 1.2 * sc, self.seed + 31) - 1))[..., None]

        # 4a. rover shadow: hard edged, so it makes false edges
        shadow_frac = 0.0
        if c["shadow"]:
            az = c.get("sun_azimuth_deg")                  # per-call override wins
            sun_az = math.radians(az) if az is not None else self.sun_az
            rel = sun_az - pose.theta                      # direction of the sun, body frame
            alpha = rel + math.pi                          # direction the shadow points
            dx, dy = math.cos(alpha), math.sin(alpha)
            length = c["body_height_m"] / math.tan(math.radians(c["sun_elevation_deg"]))
            reach = length + 0.5 * c["body_length_m"]
            half_w = 0.5 * (c["body_length_m"] * abs(math.sin(alpha))
                            + c["body_width_m"] * abs(math.cos(alpha)))
            along = gx * dx + gy * dy
            perp = -gx * dy + gy * dx
            mask = (along >= 0) & (along <= reach) & (np.abs(perp) <= half_w)
            img *= np.where(mask, c["shadow_factor"], 1.0)[..., None]
            shadow_frac = float(mask.mean())

        # 4b. glare: bright washed-out blob plus a small overall gain
        glare = False
        if c["glare"] and rng.random() < c["glare_prob"]:
            glare = True
            cx, cy = rng.uniform(0.2, 0.8, 2) * n
            sigma = rng.uniform(*c["glare_sigma_frac"]) * n
            amp = rng.uniform(*c["glare_intensity"])
            r2 = (self.px_grid_x - cx) ** 2 + (self.px_grid_y - cy) ** 2
            img = img * 1.15 + (amp * np.exp(-r2 / (2 * sigma ** 2)))[..., None]

        # 4c. motion blur: forward speed blurs along the image's vertical axis,
        #     vibration adds a randomly oriented blur
        m_per_px = c["footprint_m"] / n
        len_speed = abs(v_ground) * c["exposure_s"] / m_per_px if c["motion_blur"] else 0.0
        len_vib = c["vib_blur_px"] * vibration if (c["motion_blur"] and c["vibration"]) else 0.0
        k = _line_kernel(len_speed, math.pi / 2)
        if k is not None:
            img = cv2.filter2D(img, -1, k, borderType=cv2.BORDER_REFLECT)
        k = _line_kernel(len_vib, rng.uniform(0, math.pi))
        if k is not None:
            img = cv2.filter2D(img, -1, k, borderType=cv2.BORDER_REFLECT)

        # 5. sensor noise, clip to 8 bit
        if c["sensor_noise_std"] > 0:
            img = img + rng.normal(0.0, c["sensor_noise_std"], img.shape)
        out = np.clip(img, 0, 255).astype(np.uint8)

        info = {
            "labels": labels.astype(np.int8),
            "tilt_deg": (math.degrees(pitch), math.degrees(roll)),
            "blur_px": float(len_speed + len_vib),
            "glare": glare,
            "shadow_frac": shadow_frac,
            "saturated_frac": float((out.max(axis=2) >= 250).mean()),
        }
        return out, info
