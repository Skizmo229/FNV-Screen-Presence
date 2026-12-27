# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Jane's mouth. Her lips are full, so a mouth is four lines from corner to corner: the outer and the inner edge of the
upper and of the lower lip. The round mouths are in round_mouth.py."""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, even_stroke, joined, with_widths
from .round_mouth import ROUND, draw_round_mouth
from .tones import INK, LIP_LINE, LOWER_LIP, TEETH, TONGUE, UPPER_LIP

MIDDLE_X, LINE_Y = 488, 635.5   # the middle of her mouth, on the line where her lips meet
LIP_POINTS = 121                # of each of the four lines
EVERY = 6                       # so many of them are one point of a brush line


class _Mouth(NamedTuple):
    """How a mouth differs from the closed one."""

    half_width: float
    upper_rise: float           # how far the upper lip goes up
    lower_drop: float           # and the lower one down
    fullness: float             # of the lips; they get thinner when they are stretched
    teeth: float                # how much of the opening they fill
    tongue: float


MOUTH = {
    "closed": _Mouth(48, 0, 0, 1.0, 0, 0),
    "small": _Mouth(45, 3, 7, 0.97, 0.6, 0),
    "teeth": _Mouth(49, 4, 7, 0.94, 1.0, 0),
    "ee": _Mouth(55, 5, 9, 0.88, 1.0, 0),
    "half": _Mouth(47, 5, 15, 0.95, 0.5, 0.5),
    "wide": _Mouth(49, 7, 25, 0.93, 0.42, 0.7),
    "big": _Mouth(51, 9, 37, 0.9, 0.36, 0.8),
    "n": _Mouth(46, 4, 8, 0.96, 0.55, 0.9),
    "l": _Mouth(47, 5, 13, 0.94, 0.42, 1.6),
    "th": _Mouth(47, 5, 10, 0.95, 0.5, 1.3),
    "fv": _Mouth(47, 4, 2, 0.95, 1.0, 0),
}


class _Lips(NamedTuple):
    """The edges of her lips, each from the left corner to the right one, with the same x everywhere."""

    outer_upper: np.ndarray
    inner_upper: np.ndarray
    inner_lower: np.ndarray
    outer_lower: np.ndarray


def draw_mouth(name: str, smile: bool) -> Layer:
    """Her mouth with that name, smiling or not."""
    if name in ROUND:
        return draw_round_mouth(name, smile)
    layer = Layer()
    mouth = MOUTH[name]
    lift = 3.5 if smile else -5         # of the corners
    sag = 0.35 * lift                   # a smile bends the middle down, a frown bends it up
    half_width = mouth.half_width + (1.5 if smile else -2)
    lips = _edges(mouth, half_width, lift, sag)

    _paint_corners(layer, half_width, lift, smile)
    layer.area(joined(lips.outer_upper, lips.inner_lower[::-1]), UPPER_LIP)
    layer.area(joined(lips.inner_upper, lips.outer_lower[::-1]), LOWER_LIP)
    layer.area(joined(lips.outer_upper, lips.inner_upper[::-1]), UPPER_LIP)
    if name == "closed":
        layer.line(with_widths(lips.inner_upper, [0, 0.15, 0.5, 0.85, 1], [3, 3.6, 4.6, 3.6, 3])[::EVERY], INK)
    else:
        _paint_opening(layer, name, half_width, lips, sag)
    if name == "fv":
        _paint_teeth_on_lip(layer, lips)

    lower_edge = with_widths(lips.outer_lower, [0, 0.2, 0.5, 0.8, 1], [2, 4.6, 6.6, 4.6, 2])
    layer.line(lower_edge[::EVERY], LIP_LINE)
    full = mouth.fullness
    shine_y = LINE_Y + mouth.lower_drop + 9.5 * full + sag * 0.4
    layer.area(ellipse(MIDDLE_X - 2, shine_y, half_width * 0.3, 2.6 * full), 196, 1.3)
    layer.area(ellipse(MIDDLE_X, LINE_Y - mouth.upper_rise - 9 * full, half_width * 0.22, 1.8), 112, 1.2)
    return layer


def _edges(mouth: _Mouth, half_width: float, lift: float, sag: float) -> _Lips:
    """The four lines. Each is given by its left half: (share of the half width, y), from the corner to the middle."""
    _, up, down, full, *_ = mouth
    corners = np.array([[MIDDLE_X - half_width, LINE_Y - 4 - lift], [MIDDLE_X + half_width, LINE_Y - 4 - lift]])

    def edge(points: list[tuple[float, float]]) -> np.ndarray:
        """A line from corner to corner through these points and their mirror images."""
        left = [(MIDDLE_X - half_width * share, y) for share, y in points]
        right = [(MIDDLE_X + half_width * share, y) for share, y in points if share > 0][::-1]
        line = curve([corners[0], *left, *right, corners[1]])
        x = np.linspace(line[0, 0], line[-1, 0], LIP_POINTS)
        return np.column_stack([x, np.interp(x, np.maximum.accumulate(line[:, 0]), line[:, 1])])

    y = LINE_Y
    thick = 17.5 * full
    return _Lips(
        outer_upper=edge([
            (0.8, y - 7.8 * full - up * 0.7 - lift * 0.6),
            (0.55, y - 13.6 * full - up * 0.9 - lift * 0.25),
            (0.3, y - thick - 0.8 - up),
            (0.16, y - thick - 1.2 - up),
            (0, y - thick + 1.8 - up),
        ]),
        inner_upper=edge([
            (0.62, y - 1 - up * 0.72 - lift * 0.42),
            (0.3, y - up + sag * 0.3),
            (0, y + 1.2 - up + sag * 0.5),
        ]),
        inner_lower=edge([
            (0.62, y + 0.5 + down * 0.72 - lift * 0.42 + 0.6),
            (0.3, y + down + sag * 0.3 + 0.6),
            (0, y + 1.6 + down + sag * 0.5),
        ]),
        outer_lower=edge([
            (0.8, y + 7.6 * full + down * 0.7 - lift * 0.5),
            (0.55, y + 15.6 * full + down * 0.92 - lift * 0.15),
            (0.28, y + 19.6 * full + down),
            (0, y + 20.6 * full + down),
        ]),
    )


def _paint_corners(layer: Layer, half_width: float, lift: float, smile: bool) -> None:
    """The small lines at both corners, which go up or down."""
    y = LINE_Y - 4 - lift
    inner, middle, outer = (y + 1.5, y - 0.5, y - 4.5) if smile else (y - 1.5, y + 1.5, y + 6)
    for outward in (-1, 1):
        x = MIDDLE_X + outward * half_width
        layer.line([(x - outward * 5, inner, 4), (x + outward * 3, middle, 4), (x + outward * 11, outer, 1)])


def _paint_opening(layer: Layer, name: str, half_width: float, lips: _Lips, sag: float) -> None:
    """What is between her lips: teeth and tongue in the dark."""
    _, up, down, _, teeth, tongue = MOUTH[name]
    opening = joined(lips.inner_upper, lips.inner_lower[::-1])
    inside = mask_of(opening)
    height = up + down
    layer.area(opening, INK)
    if tongue:
        y = LINE_Y + down + sag * 0.5 - height * 0.12 * tongue + 5
        layer.area(ellipse(MIDDLE_X, y, half_width * 0.55, height * 0.36 * tongue + 3), TONGUE, 0.5, inside)
    if teeth:
        lower_edge = lips.inner_upper + (0, max(4.5, height * teeth))
        layer.area(joined(lips.inner_upper - (0, 1), lower_edge[::-1]), TEETH, 0.2, inside)
    if name in ("teeth", "ee"):         # where the rows of teeth meet
        meeting = even_stroke((lips.inner_upper + lips.inner_lower) / 2, 2.2)
        layer.line(meeting[EVERY:-EVERY:EVERY], INK + 40, 0.2, inside)
    if name in ("l", "th", "n"):        # the tongue at her upper teeth
        y = LINE_Y - up + height * (0.62 if name == "l" else 0.72)
        layer.area(ellipse(MIDDLE_X, y, half_width * 0.34, height * 0.3), TONGUE + 18, 0.4, inside)
    layer.line(with_widths(lips.inner_upper, [0, 0.2, 0.8, 1], [2, 3.4, 3.4, 2])[::EVERY], INK, 0.2)


def _paint_teeth_on_lip(layer: Layer, lips: _Lips) -> None:
    """The upper teeth on the lower lip, for "f" and "v"."""
    upper_edge = lips.inner_upper + (0, 3)
    teeth = joined(upper_edge, (upper_edge + (0, 7))[::-1])[8:-8]
    layer.area(teeth, TEETH, 0.3, mask_of(joined(lips.inner_upper, lips.outer_lower[::-1])))
    layer.line(even_stroke(lips.inner_upper, 3.4)[::EVERY], INK, 0.2)
