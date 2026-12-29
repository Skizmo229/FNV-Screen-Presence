# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Marilyn's mouth. Her lips are full and dark, so a mouth is four lines from corner to corner: the outer and the inner
edge of the upper and of the lower lip. The round mouths are in round_mouth.py.

When she says nothing her lips are pursed ("small"), with a sliver of teeth in the middle, as in the game's picture. A
gap from corner to corner would look like buck teeth.
"""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, joined, with_widths
from .round_mouth import ROUND, draw_round_mouth
from .tones import INK, LIP_LINE, LIP_SHINE, LOWER_LIP, TEETH, TONGUE, UPPER_LIP

MIDDLE_X, LINE_Y = 511.5, 613   # the middle of her mouth, on the line where her lips meet
LIP_POINTS = 141                # of each of the four lines
PURSED = "small"
PURSED_WIDTH = 0.5              # how far those lips are open, of the half width
LIFTS = {"small": 3.0, "closed": 3.0, "wide": 6.5, "big": 7.5}     # of the corners in a smile
USUAL_LIFT, GRIM_LIFT = 5.5, -3.2       # without a smile her mouth is almost straight


class _Mouth(NamedTuple):
    """How a mouth differs from the closed one."""

    half_width: float
    upper_rise: float           # how far the upper lip goes up
    lower_drop: float           # and the lower one down
    fullness: float             # of the lips; they get thinner when they are stretched
    teeth: float                # how much of the opening they fill
    tongue: float


MOUTH = {
    "closed": _Mouth(62, 0, 0, 1.0, 0, 0),
    "small": _Mouth(62, 4.4, 1.8, 1.0, 1.0, 0),
    "teeth": _Mouth(62, 5, 8, 0.93, 1.0, 0),
    "ee": _Mouth(68, 6, 10, 0.86, 1.0, 0),
    "half": _Mouth(60, 5.5, 14, 0.88, 0.55, 0.5),
    "wide": _Mouth(61.5, 6.5, 18.5, 0.84, 0.5, 0.65),
    "big": _Mouth(63, 6.5, 23, 0.8, 0.46, 0.7),
    "n": _Mouth(59, 5, 9, 0.95, 0.55, 0.9),
    "l": _Mouth(60, 6, 15, 0.93, 0.42, 1.6),
    "th": _Mouth(60, 6, 12, 0.93, 0.5, 1.3),
    "fv": _Mouth(60, 5, 2, 0.94, 1.0, 0),
}


class _Lips(NamedTuple):
    """The edges of her lips, each from the left corner to the right one, with the same x everywhere."""

    outer_upper: np.ndarray
    inner_upper: np.ndarray
    inner_lower: np.ndarray
    outer_lower: np.ndarray


class _Shape(NamedTuple):
    """What is worked out once for a mouth."""

    name: str
    mouth: _Mouth
    half_width: float
    lift: float                 # of the corners
    sag: float                  # a smile bends the middle down, a frown bends it up


def draw_mouth(name: str, smile: bool) -> Layer:
    """Her mouth with that name, smiling or not."""
    if name in ROUND:
        return draw_round_mouth(name, smile)
    lift = LIFTS.get(name, USUAL_LIFT) if smile else GRIM_LIFT
    shape = _Shape(name, MOUTH[name], MOUTH[name].half_width + (1.5 if smile else -2.5), lift, 0.35 * lift)
    lips = _edges(shape)
    layer = Layer()
    _paint_corners(layer, shape)
    layer.area(joined(lips.outer_upper, lips.inner_lower[::-1]), UPPER_LIP)
    layer.area(joined(lips.inner_upper, lips.outer_lower[::-1]), LOWER_LIP)
    layer.area(joined(lips.outer_upper, lips.inner_upper[::-1]), UPPER_LIP)
    if name == "closed":
        layer.line(with_widths(lips.inner_upper, [0, 0.15, 0.5, 0.85, 1], [3, 4.4, 5, 4.4, 3])[::6], INK)
    elif name == PURSED:
        _paint_sliver(layer, shape, lips)
    else:
        _paint_opening(layer, shape, lips)
    if name == "fv":
        _paint_teeth_on_lip(layer, lips)
    _paint_outline(layer, shape, lips)
    return layer


def _edges(shape: _Shape) -> _Lips:
    """The four lines. Each is given by its left half: (share of the half width, y), from the corner to the middle."""
    (_, up, down, full, *_), half_width, lift, sag = shape[1:]
    corners = np.array([[MIDDLE_X - half_width, LINE_Y - 1 - lift], [MIDDLE_X + half_width, LINE_Y - 1 - lift]])

    def edge(points: list[tuple[float, float]]) -> np.ndarray:
        """A line from corner to corner through these points and their mirror images."""
        left = [(MIDDLE_X - half_width * share, y) for share, y in points]
        right = [(MIDDLE_X + half_width * share, y) for share, y in points if share > 0][::-1]
        line = curve([corners[0], *left, *right, corners[1]])
        x = np.linspace(line[0, 0], line[-1, 0], LIP_POINTS)
        return np.column_stack([x, np.interp(x, np.maximum.accumulate(line[:, 0]), line[:, 1])])

    y = LINE_Y
    if shape.name == PURSED:    # an almond: highest in the middle, and it runs out in points where her lips meet
        meeting = edge([(0.62, y + 0.6 - lift * 0.42), (0.27, y + 0.9 + sag * 0.3), (0, y + 0.9 + sag * 0.5)])
        aside = np.clip(np.abs(meeting[:, 0] - MIDDLE_X) / (half_width * PURSED_WIDTH), 0, 1)
        almond = ((1 + np.cos(np.pi * aside)) / 2)[:, None] * (0, 1)
        inner_upper, inner_lower = meeting - almond * up, meeting + almond * down
        up = down = 0           # its outside doesn't move
    else:
        inner_upper = edge([
            (0.62, y - up * 0.72 - lift * 0.42),
            (0.27, y - up + sag * 0.3),
            (0.12, y - up + sag * 0.45),
            (0, y + 0.6 - up + sag * 0.5),
        ])
        inner_lower = edge([
            (0.62, y + 0.8 + down * 0.72 - lift * 0.42),
            (0.27, y + down + sag * 0.3 + 0.8),
            (0.12, y + down + sag * 0.45 + 0.8),
            (0, y + 0.9 + down + sag * 0.5),
        ])
    outer_upper = edge([
        (0.8, y - 9.5 * full - up * 0.6 - lift * 0.6),
        (0.61, y - 16.5 * full - up * 0.8 - lift * 0.3),
        (0.42, y - 23 * full - up),
        (0.25, y - 25.4 * full - up),
        (0.11, y - 21.8 * full - up),
        (0, y - 19 * full - up),
    ])
    outer_lower = edge([
        (0.9, y + 0.4 + down * 0.25 - lift * 0.8),
        (0.8, y + 4.5 * full + down * 0.55 - lift * 0.5),
        (0.7, y + 11 * full + down * 0.78 - lift * 0.35),
        (0.58, y + 18 * full + down * 0.9 - lift * 0.2),
        (0.42, y + 25.5 * full + down),
        (0.21, y + 30 * full + down),
        (0, y + 31 * full + down),
    ])
    return _Lips(outer_upper, inner_upper, inner_lower, outer_lower)


def _paint_corners(layer: Layer, shape: _Shape) -> None:
    """Her corners run out in a point."""
    y = LINE_Y - 1 - shape.lift
    for outward in (-1, 1):
        x = MIDDLE_X + outward * shape.half_width
        layer.line([
            (x - outward * 9, y + 0.4 * shape.lift, 6), (x, y, 5), (x + outward * 8, y - 0.35 * shape.lift, 1),
        ], LIP_LINE)


def _paint_sliver(layer: Layer, shape: _Shape, lips: _Lips) -> None:
    """The teeth between her pursed lips."""
    layer.area(joined(lips.inner_upper, lips.inner_lower[::-1]), TEETH * 0.93)
    widths = [3, 4.2, 3.8, 2.6, 3.8, 4.2, 3]
    layer.line(with_widths(lips.inner_upper, [0, 0.16, 0.34, 0.5, 0.66, 0.84, 1], widths)[::4], INK, 0.2)
    is_open = np.abs(lips.inner_lower[:, 0] - MIDDLE_X) < shape.half_width * PURSED_WIDTH * 0.9
    lower = with_widths(lips.inner_lower[is_open], [0, 0.3, 0.5, 0.7, 1], [0.8, 1.9, 1.7, 1.9, 0.8])
    layer.line(lower[::4], LIP_LINE, 0.2)


def _paint_opening(layer: Layer, shape: _Shape, lips: _Lips) -> None:
    """What is between her lips: teeth and tongue in the dark."""
    name, (_, up, down, _, teeth, tongue), half_width, _, sag = shape
    opening = joined(lips.inner_upper, lips.inner_lower[::-1])
    inside = mask_of(opening)
    height = up + down
    layer.area(opening, INK)
    if tongue:
        y = LINE_Y + down + sag * 0.5 - height * 0.12 * tongue + 5
        layer.area(ellipse(MIDDLE_X, y, half_width * 0.52, height * 0.36 * tongue + 3), TONGUE, 0.5, inside)
    if teeth:
        lower_edge = lips.inner_upper + (0, max(4.5, height * teeth))
        layer.area(joined(lips.inner_upper - (0, 1), lower_edge[::-1]), TEETH, 0.2, inside)
    if name in ("teeth", "ee"):         # where the rows of teeth meet
        meeting = with_widths((lips.inner_upper + lips.inner_lower) / 2, [0, 1], [2.2, 2.2])
        layer.line(meeting[6:-6:6], INK + 40, 0.2, inside)
    if name in ("l", "th", "n"):        # the tongue at her upper teeth
        y = LINE_Y - up + height * (0.62 if name == "l" else 0.72)
        layer.area(ellipse(MIDDLE_X, y, half_width * 0.32, height * 0.3), TONGUE + 18, 0.4, inside)
    layer.line(with_widths(lips.inner_upper, [0, 0.2, 0.8, 1], [2, 3.6, 3.6, 2])[::6], INK, 0.2)


def _paint_teeth_on_lip(layer: Layer, lips: _Lips) -> None:
    """The upper teeth on the lower lip, for "f" and "v"."""
    upper_edge = lips.inner_upper + (0, 3)
    teeth = joined(upper_edge, (upper_edge + (0, 8))[::-1])[10:-10]
    layer.area(teeth, TEETH, 0.3, mask_of(joined(lips.inner_upper, lips.outer_lower[::-1])))
    layer.line(with_widths(lips.inner_upper, [0, 1], [3.6, 3.6])[::6], INK, 0.2)


def _paint_outline(layer: Layer, shape: _Shape, lips: _Lips) -> None:
    """The outline of both lips, thicker below, and their shine."""
    _, (_, up, down, full, *_), half_width, _, sag = shape
    if shape.name == PURSED:
        up = down = 0
    layer.line(with_widths(lips.outer_upper, [0, 0.2, 0.8, 1], [2, 3.4, 3.4, 2])[::4], LIP_LINE, 0.2)
    widths = [1, 3.4, 5.2, 6.8, 5.2, 3.4, 1]
    layer.line(with_widths(lips.outer_lower, [0, 0.14, 0.3, 0.5, 0.7, 0.86, 1], widths)[::6], LIP_LINE, 0.2)
    lower_y = LINE_Y + down + 15 * full + sag * 0.4
    layer.area(ellipse(MIDDLE_X - 4, lower_y, half_width * 0.26, 3 * full), LIP_SHINE, 1.4)
    upper = ellipse(MIDDLE_X - half_width * 0.24, LINE_Y - up - 17 * full, half_width * 0.12, 2, -14)
    layer.area(upper, 134, 1)
