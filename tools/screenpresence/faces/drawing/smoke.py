# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The smoke of Victor's cigarette and of the soldier's cigar, as it is when they have held still for a while.

The plugin draws the smoke itself while the game runs, because it never stops moving (smoke_drawing.cpp). This is the
same ribbon at one moment. It is here for the previews: the smoke crosses the hat and the wall, and is part of the
picture that has to look right.
"""
from __future__ import annotations

from typing import NamedTuple

import numpy as np
from scipy import ndimage

from .layer import DRAWING_SIZE, SCALE, Layer
from .shapes import curve, joined, with_widths

PIECES = 70                     # of the ribbon, from the ember up
STRENGTH = 0.88
EDGE_STRENGTH = 0.85


class SmokeKind(NamedTuple):
    """How smoke rises. Lengths are in picture points."""

    seconds: float              # how long a bit of it can be seen
    tone: float
    edge_tone: float
    near_sway: float            # how far it sways to both sides, soon after it left the ember
    far_sway: float             # and what is added until it is gone
    drift: float                # how far it has gone to the right when it is gone
    drift_power: float
    rise: float
    rise_power: float


VICTORS_SMOKE = SmokeKind(3.4, 142, 22, 2, 30, 10, 1, 265, 0.92)
# this one goes away to the side, or it would rise through his face
SOLDIERS_SMOKE = SmokeKind(3.0, 250, 46, 1.5, 20, -175, 0.9, 285, 1.05)


def draw_smoke(ember: np.ndarray, kind: SmokeKind) -> Layer:
    """A ribbon of smoke that rises from the ember, a point on the screen."""
    age_s = np.linspace(0, kind.seconds, PIECES)
    age = age_s / kind.seconds              # 0 when it leaves the ember, 1 when it is gone
    path = _path(ember, kind, age_s, age)
    # a flat band that turns as it rises: now broad, now seen from the side
    width = (4 + 25 * age ** 0.75) * (0.3 + 0.7 * np.abs(np.cos(-np.pi * age_s / 1.05 + 0.7 * age_s)))
    along = np.gradient(path, axis=0)
    side = np.stack([-along[:, 1], along[:, 0]], 1) / (np.hypot(*along.T)[:, None] + 1e-9) * width[:, None] / 2
    edges = [curve(ndimage.gaussian_filter1d(path + way * side, 2.2, axis=0, mode="nearest")[::3]) for way in (-1, 1)]

    smoke = Layer().area(joined(edges[0], edges[1][::-1]), kind.tone, 0.4)
    for edge in edges:
        line = with_widths(edge, [0, 0.1, 0.6, 1], [1.8, 3.2, 3.6, 2])
        smoke.line(line[::6], kind.edge_tone, 0.2, strength=EDGE_STRENGTH)
    fade = np.interp(age, [0, 0.03, 0.5, 1], [0.5, 1, 1, 0])
    heights = (np.arange(DRAWING_SIZE) + 0.5) / SCALE - 0.5
    seen = np.interp(heights, path[::-1, 1], fade[::-1], left=0, right=0.35).astype(np.float32)
    return smoke.only(seen[:, None] * STRENGTH)


def _path(ember: np.ndarray, kind: SmokeKind, age_s: np.ndarray, age: np.ndarray) -> np.ndarray:
    """The middle of the ribbon, from the ember up."""
    sway = kind.near_sway * age + kind.far_sway * age ** 1.25
    # what left the ember earlier is further along in the same slow waves
    waves = (np.sin(-2 * np.pi * age_s / 1.9 + 1.0 * age_s) + 0.3 * np.sin(-2 * np.pi * age_s / 0.83 - 0.6 * age_s))
    x = ember[0] + sway * waves + kind.drift * age ** kind.drift_power
    y = ember[1] - kind.rise * age ** kind.rise_power - 0.02 * np.arange(PIECES)
    return np.stack([x, np.minimum.accumulate(y)], 1)
