"""Ground labels used by the stand-in photo generator, and a pose."""
from dataclasses import dataclass
from enum import IntEnum


class Label(IntEnum):
    UNKNOWN = 0
    VIABLE = 1
    DEBRIS = 2
    ROCK_ROOT = 3
    BURN_CRUST = 4


@dataclass
class Pose:
    x: float        # m
    y: float        # m
    theta: float    # rad
