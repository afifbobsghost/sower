import cv2
import numpy as np

PICTURE_PX = 64
CROP_PX = 32
N_FEATURES = 23
FEATURE_NAMES = ["B mean", "G mean", "R mean", "B std", "G std", "R std", "hue mean", "saturation mean", "value mean",
                 "hue std", "saturation std", "value std", "gray mean", "texture strength", "roughness (Laplacian var)",
                 "roughness / brightness^2", "edge fraction", "dark fraction", "washed-out fraction",
                 "log(B/G) mean", "log(B/G) std", "log(R/G) mean", "log(R/G) std"]

def prepare(picture):
    height, width = picture.shape[:2]
    side = min(height, width)
    top = (height - side) // 2
    left = (width - side) // 2
    square = picture[top:top + side, left:left + side]

    if side != PICTURE_PX:
        square = cv2.resize(square, (PICTURE_PX, PICTURE_PX), interpolation=cv2.INTER_AREA)

    start = (PICTURE_PX - CROP_PX) // 2
    return np.ascontiguousarray(square[start:start + CROP_PX, start:start + CROP_PX])

def features(patch):
    f = []

    for image in (patch, cv2.cvtColor(patch, cv2.COLOR_BGR2HSV)):
        mean, std = cv2.meanStdDev(image)
        f += list(mean.ravel()) + list(std.ravel())

    gray = cv2.cvtColor(patch, cv2.COLOR_BGR2GRAY)
    grayMean, grayStd = cv2.meanStdDev(gray)
    grayMean = float(grayMean[0, 0])
    grayStd = float(grayStd[0, 0])
    lapStd = float(cv2.meanStdDev(cv2.Laplacian(gray, cv2.CV_64F))[1][0, 0])
    lapVar = lapStd * lapStd

    f += [grayMean,
          grayStd / (grayMean + 1.0),
          lapVar,
          lapVar / ((grayMean + 1.0) ** 2),
          np.count_nonzero(cv2.Canny(gray, 60, 120)) / gray.size,
          np.count_nonzero(gray < 25) / gray.size,
          np.count_nonzero(patch.max(axis=2) >= 250) / gray.size]

    blue = patch[..., 0].astype(np.float64) + 1.0
    green = patch[..., 1].astype(np.float64) + 1.0
    red = patch[..., 2].astype(np.float64) + 1.0
    for ratio in (np.log(blue / green), np.log(red / green)):
        f += [float(ratio.mean()), float(ratio.std())]

    return np.array(f, np.float64)
