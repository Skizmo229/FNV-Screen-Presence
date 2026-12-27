# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Yes Man's mouths under the line of his grin. The round ones are in round_mouth.py.

What isn't black is empty: the wall shines through his teeth.
"""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, joined, mirrored, with_widths
from .grin import HOOK_X, frown_line, grin_line, paint_dimples
from .lines import INK, INK_FINE, MIDDLE_X, TONGUE
from .round_mouth import ROUND, draw_round_mouth


class _Mouth(NamedTuple):
    """The measures of an open mouth that smiles."""

    lip_y: float                # how low the middle of his upper lip is
    half_width: float           # of the opening under it
    depth: float
    teeth: float                # how far the upper ones hang down
    tongue: float               # how much of it is seen


OPEN = {
    "small": _Mouth(633, 122, 42, 14, 0),
    "half": _Mouth(620, 152, 84, 26, 0.55),
    "wide": _Mouth(608, 175, 136, 42, 0.85),
    "big": _Mouth(603, 185, 182, 53, 1),
    "teeth": _Mouth(626, 158, 42, 0, 0),
    "ee": _Mouth(616, 192, 58, 0, 0),
    "n": _Mouth(631, 126, 48, 13, 0),
    "l": _Mouth(621, 142, 76, 20, 0),
    "th": _Mouth(625, 142, 58, 17, 0),
    "fv": _Mouth(629, 134, 27, 0, 0),
}
CLOSED_SMILE_Y, CLOSED_GRIM_Y = 652, 626
BOTH_ROWS = ("teeth", "ee", "fv")       # the mouths that are filled with teeth
BOWL = [        # how wide a mouth is at each share of its depth, as in the original
    (0, 1.0), (0.16, 0.935), (0.32, 0.87), (0.45, 0.82), (0.57, 0.765), (0.69, 0.7), (0.8, 0.615), (0.885, 0.51),
    (0.945, 0.39), (0.982, 0.24), (1, 0),
]
RIM = 8.5                       # the width of the line around his teeth
# his tongue is a heart that lies on the bottom of his mouth: shares of its width and of its height
TONGUE_SHAPE = [
    (-0.93, -0.42), (-0.8, -0.86), (-0.45, -1.02), (-0.16, -0.86), (0, -0.64), (0.2, -0.86), (0.5, -1.0),
    (0.85, -0.82), (0.97, -0.4), (0.76, -0.1), (0.3, None), (-0.3, None), (-0.72, -0.1),
]


class _Opening(NamedTuple):
    """An open mouth, as it is drawn."""

    upper_edge: np.ndarray      # from the left to the right
    lower_edge: np.ndarray      # from the right to the left
    mask: np.ndarray
    lip_y: float
    half_width: float
    depth: float

    @property
    def left_y(self) -> float:
        """How high its left corner is."""
        return self.upper_edge[0, 1]

    @property
    def bottom_y(self) -> float:
        """Its lowest point."""
        return self.lip_y + self.depth


def draw_mouth(name: str, smile: bool) -> Layer:
    """His mouth with that name, smiling or not."""
    if name in ROUND:
        return draw_round_mouth(name, smile)
    layer = Layer()
    if name == "closed":
        low_y = CLOSED_SMILE_Y if smile else CLOSED_GRIM_Y
        line = grin_line(low_y) if smile else frown_line(low_y)
    else:
        mouth = OPEN[name]
        lip_y, half_width, depth = mouth.lip_y, mouth.half_width, mouth.depth
        if not smile:
            lip_y, half_width, depth = lip_y + 4 if lip_y < 620 else 622, half_width * 0.8, depth * 0.9
        line = grin_line(lip_y) if smile else frown_line(lip_y, half_width + 17, 13)
        _paint_open(layer, name, _opening_under(line, lip_y, half_width, depth))
        low_y = lip_y + depth
    layer.line(_lip_stroke(line, smile, is_closed=name == "closed"), INK)
    if smile:
        paint_dimples(layer, HOOK_X)
    _paint_lower_lip(layer, name, low_y, 0 if name == "closed" else half_width)
    return layer


def _lip_stroke(line: np.ndarray, smile: bool, is_closed: bool) -> np.ndarray:
    """The line of his mouth as a brush line."""
    points = line[::6]
    if smile:
        widths = [2.5, 7.5, 9.5, 8.5, 11 if is_closed else 10, 8.5, 9.5, 7.5, 2.5]
        return with_widths(points, [0, 0.05, 0.12, 0.3, 0.5, 0.7, 0.88, 0.95, 1], widths)
    return with_widths(points, [0, 0.06, 0.2, 0.5, 0.8, 0.94, 1], [1.5, 6.5, 9, 10, 9, 6.5, 1.5])


def _paint_lower_lip(layer: Layer, name: str, y: float, half_width: float) -> None:
    """The shadow of the lower lip, and the lip itself under the teeth of "f" and "v"."""
    x = MIDDLE_X
    if name in ("closed", "small", "teeth", "n", "fv"):
        shadow_y = y + (19 if name == "fv" else 22)
        shadow = [(-34, -2, 1.5), (-15, 3, 6), (0, 4, 7), (15, 3, 6), (34, -2, 1.5)]
        layer.line([(x + dx, shadow_y + dy, width) for dx, dy, width in shadow], INK)
    if name == "fv":
        lip = [(-0.6, -9, 3), (-0.38, -1.5, 8), (0, 3.5, 12), (0.38, -1.5, 8), (0.6, -9, 3)]
        layer.line([(x + half_width * share, y + dy, width) for share, dy, width in lip], INK)


def _opening_under(line: np.ndarray, lip_y: float, half_width: float, depth: float) -> _Opening:
    """The opening that hangs from the line of his lip."""
    upper_edge = line[np.abs(line[:, 0] - MIDDLE_X) <= half_width]
    right_y, bottom_y = upper_edge[-1, 1], lip_y + depth
    right_side = [(MIDDLE_X + half_width * wide, right_y + (bottom_y - right_y) * deep) for deep, wide in BOWL]
    lower_edge = curve(joined(right_side, mirrored(right_side, MIDDLE_X)[-2::-1]))
    return _Opening(upper_edge, lower_edge, mask_of(joined(upper_edge, lower_edge)), lip_y, half_width, depth)


def _paint_open(layer: Layer, name: str, opening: _Opening) -> None:
    """What is seen in the opening."""
    mouth = OPEN[name]
    layer.fill(_rows_of_teeth(name, opening) if name in BOTH_ROWS else opening.mask, INK)
    if mouth.tongue:
        layer.area(_tongue(opening, mouth.tongue), TONGUE, 0.3, opening.mask)
    if mouth.teeth:
        layer.cut(mask_of(_upper_teeth(opening, mouth.teeth)))
    if name in ("l", "n", "th"):        # his tongue at his upper teeth, or between them
        y = opening.lip_y + opening.depth * {"l": 0.55, "n": 0.6, "th": 0.62}[name]
        half_width, half_height = opening.half_width * 0.4, opening.depth * (0.3 if name == "th" else 0.36)
        layer.area(ellipse(MIDDLE_X, y, half_width, half_height), TONGUE, 0.3, opening.mask)
        if name == "th":
            fold = [
                (MIDDLE_X - half_width * 0.02, y - half_height * 0.4, 1.5), (MIDDLE_X, y, 4),
                (MIDDLE_X, y + half_height * 0.5, 1.5),
            ]
            layer.line(fold, INK_FINE, 0.3)


def _rows_of_teeth(name: str, opening: _Opening) -> np.ndarray:
    """A mask of the ink of a mouth full of teeth: the line around them, and the one where the two rows meet.

    There are no lines between the single teeth of a row (chosen after trying them).
    """
    upper_edge, lower_edge, half_width = opening.upper_edge, opening.lower_edge, opening.half_width
    left_y, bottom_y = opening.left_y, opening.bottom_y
    middle = (MIDDLE_X, (left_y + bottom_y) / 2)
    smaller = ((half_width - RIM * 1.5) / half_width, 1 - 2 * RIM / (bottom_y - left_y + 20))
    teeth = joined(upper_edge + (0, RIM * 0.55), np.array([middle]) + (lower_edge - middle) * smaller)
    is_tooth = mask_of(teeth) * opening.mask
    ink = opening.mask * (1 - is_tooth)
    if name == "fv":            # only the upper row is seen
        return ink
    top_y = np.interp(MIDDLE_X, *upper_edge.T)
    end_y, side_y = left_y + opening.depth * 0.12, (left_y + opening.lip_y) / 2 + opening.depth * 0.42
    meeting = curve([
        (MIDDLE_X - half_width * 0.93, end_y), (MIDDLE_X - half_width * 0.5, side_y),
        (MIDDLE_X, top_y + opening.depth * 0.52),
        (MIDDLE_X + half_width * 0.5, side_y), (MIDDLE_X + half_width * 0.93, end_y),
    ])[::8]
    width = 11 if name == "ee" else 4.5     # for "ee" they are a little apart
    line = Layer().line(with_widths(meeting, [0, 0.3, 0.7, 1], [2, width, width, 2]), 1, 0, is_tooth)
    return np.maximum(ink, line.cover)


def _tongue(opening: _Opening, amount: float) -> np.ndarray:
    """The outline of his tongue."""
    height, half_width = 0.232 * opening.depth * (0.55 + 0.45 * amount), opening.half_width * 0.36
    x, y = MIDDLE_X - 4, opening.bottom_y - 8
    points = [
        (x + half_width * wide, y + 1 if high is None else y + height * high) for wide, high in TONGUE_SHAPE
    ]
    return curve(points, closed=True, corners=(4,))


def _upper_teeth(opening: _Opening, reach: float) -> np.ndarray:
    """The outline of his upper teeth, a band that gets thinner towards both ends."""
    share = np.linspace(-1, 1, 60)
    x = MIDDLE_X + 0.845 * opening.half_width * share
    y = np.interp(x, *opening.upper_edge.T) + 5
    return joined(np.column_stack([x, y]), np.column_stack([x, y + reach * (1 - np.abs(share) ** 2.2)])[::-1])
