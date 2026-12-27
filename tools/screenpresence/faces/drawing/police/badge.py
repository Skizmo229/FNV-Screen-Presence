# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The badge on the police robot's cap. It is the same on both sides, so only its right half is given."""
from __future__ import annotations

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, even_stroke, joined, mirrored
from ..uniformed_mouth import INK
from .tones import BADGE, BADGE_SHADE

MIDDLE_X = 505.7
# from its tip to its point
RIGHT_HALF = [
    (505.7, 201), (512, 207), (519, 211), (526.5, 212), (533, 210.5), (538.5, 207), (543, 205), (548, 208),
    (553.5, 214), (559, 220), (562, 225.5), (560.5, 231), (557, 236), (555.5, 244), (556, 253), (559, 263), (563, 272),
    (565.5, 281), (564.5, 290), (560, 299), (552, 306.5), (541, 313), (530, 317), (519, 321), (511, 324.5),
    (505.7, 327),
]
SHADED_SIDE = [(MIDDLE_X + 20, 190), (590, 190), (590, 340), (MIDDLE_X, 340), (MIDDLE_X + 36, 290)]
# two ribbons, each with its upper and its lower edge from the middle to the right
RIBBONS = [
    (
        [(505.7, 217.5), (513, 218.5), (521, 221), (528, 224), (533.5, 228), (537, 232.5)],
        [(505.7, 229.5), (514, 230), (521, 232), (527, 235), (531, 238.5)],
    ),
    (
        [(505.7, 298.5), (516, 297.5), (524, 295), (529.5, 291.5), (533, 288)],
        [(505.7, 310), (518, 308.5), (528, 305), (535, 301), (540, 296.5)],
    ),
]
RING = ellipse(MIDDLE_X, 264, 25.5, 24.5)
STAR_Y = 264.5
STAR_RADII = (21.5, 9)          # of its points, and of the corners between them
INK_LIGHTER = INK + 26          # of the fine lines
THIN = 2.6


def paint_badge(hat: Layer) -> None:
    """Paints it on the hat."""
    right = curve(RIGHT_HALF)
    outline = joined(right, mirrored(right, MIDDLE_X)[::-1])
    hat.area(outline, BADGE)
    hat.area(SHADED_SIDE, BADGE_SHADE + 18, 5, mask_of(outline))
    for half in (RIGHT_HALF, mirrored(RIGHT_HALF, MIDDLE_X)):
        hat.line(even_stroke(half, 5))
    for upper, lower in RIBBONS:
        _paint_ribbon(hat, _both_halves(upper), _both_halves(lower))
    hat.area(RING, BADGE_SHADE - 14)
    hat.line(even_stroke(np.concatenate([RING[::4], RING[:1], RING[:1]]), 3.2), INK_LIGHTER)
    _paint_star(hat)


def _both_halves(right_half: list[tuple[float, float]]) -> np.ndarray:
    """A line from its left end to its right end."""
    return joined(mirrored(right_half, MIDDLE_X)[::-1], right_half[1:])


def _paint_ribbon(hat: Layer, upper: np.ndarray, lower: np.ndarray) -> None:
    """A ribbon with the lines around it."""
    hat.area(joined(curve(upper), curve(lower[::-1])), BADGE_SHADE)
    for edge in (upper, lower):
        hat.line(even_stroke(edge, THIN), INK_LIGHTER)
    for end in (0, -1):
        hat.line(even_stroke([upper[end], (upper[end] + lower[end]) / 2, lower[end]], THIN), INK_LIGHTER)


def _paint_star(hat: Layer) -> None:
    """The star in the ring."""
    corner = np.arange(10)
    angle = np.radians(corner * 36 - 90)
    radius = np.where(corner % 2, STAR_RADII[1], STAR_RADII[0])
    star = np.column_stack([MIDDLE_X + radius * np.cos(angle), STAR_Y + radius * np.sin(angle)])
    hat.area(star, 252)
    for start, end in zip(star, np.roll(star, -1, axis=0)):
        hat.line(even_stroke([start, (start + end) / 2, end], 2.4), INK_LIGHTER)
