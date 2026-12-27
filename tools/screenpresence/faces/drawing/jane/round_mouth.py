# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Jane's round mouths: "oh", "ooh", "w", "r", and the nearly square one for "ch". She pushes her lips forward."""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import closed_stroke, curve, ellipse, oval, with_widths
from .tones import INK, LIP_LINE, LOWER_LIP, TEETH, TONGUE, UPPER_LIP

MIDDLE_X, LINE_Y = 488, 635.5   # as in mouth.py
OPENING_POINTS = 90


class _Round(NamedTuple):
    """Half widths, and heights from the line where her closed lips meet."""

    lips_half_width: float
    lips_top: float
    lips_bottom: float
    half_width: float           # of the opening
    top: float
    bottom: float
    teeth: float                # how much of the opening they fill


ROUND = {
    "oh": _Round(35, -19, 41, 22, -9, 23, 0),
    "ooh": _Round(29, -17, 31, 14, -4, 13, 0),
    "w": _Round(25, -15.5, 26, 9, -1.5, 7.5, 0),
    "r": _Round(37, -18, 28, 24, -5, 8.5, 0.6),
    "ch": _Round(38, -20, 34, 28, -8, 14, 1),
}


def draw_round_mouth(name: str, smile: bool) -> Layer:
    """Her lips around a round opening."""
    layer = Layer()
    mouth = ROUND[name]
    corner_down = 1.5 if smile else -2      # negative: they point down
    middle_y = LINE_Y + (mouth.top + mouth.bottom) / 2
    corner_y = middle_y - corner_down
    lips = _lips_outline(mouth, corner_y)
    opening = oval(MIDDLE_X, middle_y, mouth.half_width, (mouth.bottom - mouth.top) / 2,
                   power=0.75 if name == "ch" else 0.95, points=OPENING_POINTS)

    _paint_corners(layer, mouth, corner_y, corner_down)
    layer.area(lips, LOWER_LIP)
    layer.area(lips, UPPER_LIP, 0, mask_of(_above_lower_lip(mouth, corner_y)))
    layer.area(opening, INK)
    _paint_inside(layer, name, mouth, corner_y, mask_of(opening))
    layer.line(closed_stroke(opening, 2.6, every=5), INK)

    count = len(lips)
    lower_edge = lips[int(count * 0.3):int(count * 0.7)]
    layer.line(with_widths(lower_edge, [0, 0.3, 0.5, 0.7, 1], [1.5, 4.8, 6, 4.8, 1.5])[::6], LIP_LINE)
    shine_y = LINE_Y + (mouth.bottom + mouth.lips_bottom) / 2 - 1
    layer.area(ellipse(MIDDLE_X - 2, shine_y, mouth.lips_half_width * 0.3, 2.4), 196, 1.2)
    shine_y = LINE_Y + (mouth.top + mouth.lips_top) / 2 - 0.5
    layer.area(ellipse(MIDDLE_X, shine_y, mouth.lips_half_width * 0.24, 1.7), 112, 1.1)
    return layer


def _lips_outline(mouth: _Round, corner_y: float) -> np.ndarray:
    """The outer edge of her lips, given by its left half from the top to the bottom."""
    width, top, bottom = mouth.lips_half_width, mouth.lips_top, mouth.lips_bottom
    half = [
        (0, LINE_Y + top + 2.6),
        (width * 0.2, LINE_Y + top),
        (width * 0.62, LINE_Y + top * 0.66 + (corner_y - LINE_Y) * 0.3),
        (width * 0.95, corner_y - 3),
        (width * 0.93, corner_y + 4),
        (width * 0.62, LINE_Y + bottom * 0.78),
        (width * 0.28, LINE_Y + bottom),
        (0, LINE_Y + bottom + 0.8),
    ]
    left = [(MIDDLE_X - x, y) for x, y in half]
    return curve(left + [(MIDDLE_X + x, y) for x, y in half[::-1] if x > 0], closed=True)


def _above_lower_lip(mouth: _Round, corner_y: float) -> list[tuple[float, float]]:
    """The part of the picture in which her lips are the upper one."""
    return [
        (MIDDLE_X - 80, LINE_Y - 60), (MIDDLE_X + 80, LINE_Y - 60), (MIDDLE_X + 80, corner_y),
        (MIDDLE_X + mouth.half_width, corner_y), (MIDDLE_X, LINE_Y + mouth.bottom),
        (MIDDLE_X - mouth.half_width, corner_y), (MIDDLE_X - 80, corner_y),
    ]


def _paint_corners(layer: Layer, mouth: _Round, corner_y: float, corner_down: float) -> None:
    """The small lines at both corners, which go up or down."""
    for outward in (-1, 1):
        x = MIDDLE_X + outward * (mouth.lips_half_width * 0.86)
        further = MIDDLE_X + outward * (mouth.lips_half_width * 0.86 + 6)
        furthest = MIDDLE_X + outward * (mouth.lips_half_width * 0.86 + 11)
        layer.line([
            (x, corner_y + 0.5, 4), (further, corner_y - corner_down, 3), (furthest, corner_y - 1.6 * corner_down, 1),
        ])


def _paint_inside(layer: Layer, name: str, mouth: _Round, corner_y: float, inside: np.ndarray) -> None:
    """Her teeth, or her tongue."""
    if mouth.teeth:
        top = LINE_Y + mouth.top
        bottom = top + (mouth.bottom - mouth.top) * mouth.teeth
        left, right = MIDDLE_X - 60, MIDDLE_X + 60
        layer.area([(left, top - 9), (right, top - 9), (right, bottom), (left, bottom)], TEETH, 0.2, inside)
        if mouth.teeth == 1:            # both rows, and where they meet
            meeting = [
                (MIDDLE_X - mouth.half_width, corner_y - 0.5, 2.2), (MIDDLE_X, corner_y + 1, 2.2),
                (MIDDLE_X + mouth.half_width, corner_y - 0.5, 2.2),
            ]
            layer.line(meeting, INK + 40, 0.2, inside)
    elif name == "oh":
        layer.area(ellipse(MIDDLE_X, LINE_Y + mouth.bottom + 3, mouth.half_width * 0.7, 10), TONGUE, 0.5, inside)
