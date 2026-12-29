# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Marilyn's round mouths: "oh", "ooh", "w", "r", and the nearly square one for "ch". She pushes her lips forward."""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, oval, with_widths
from .tones import INK, LIP_LINE, LIP_SHINE, LOWER_LIP, TEETH, TONGUE, UPPER_LIP

MIDDLE_X, LINE_Y = 511.5, 613   # as in mouth.py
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
    "oh": _Round(44, -27, 50, 26, -10, 27, 0),
    "ooh": _Round(37, -24, 38, 16.5, -4.5, 15, 0),
    "w": _Round(32, -22, 32, 10.5, -1.5, 8.5, 0),
    "r": _Round(47, -25, 34, 28, -5.5, 9.5, 0.6),
    "ch": _Round(48, -27, 41, 33, -9, 16, 1),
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
    for first in (20, 65):              # in two halves that overlap: a line that runs over itself leaves a hole
        half = opening[np.arange(first, first + 51, 5) % OPENING_POINTS]
        layer.line(with_widths(half, [0, 1], [2.8, 2.8]), INK)
    _paint_outline(layer, lips)
    width = mouth.lips_half_width
    shine_y = LINE_Y + (mouth.bottom + mouth.lips_bottom) / 2 - 1
    layer.area(ellipse(MIDDLE_X - 3, shine_y, width * 0.3, 2.8), LIP_SHINE, 1.3)
    shine_y = LINE_Y + (mouth.top + mouth.lips_top) / 2 - 2
    layer.area(ellipse(MIDDLE_X - width * 0.24, shine_y, width * 0.13, 1.8, -12), 134, 1)
    return layer


def _lips_outline(mouth: _Round, corner_y: float) -> np.ndarray:
    """The outer edge of her lips, given by its left half from the top to the bottom."""
    width, top, bottom = mouth.lips_half_width, mouth.lips_top, mouth.lips_bottom
    half = [
        (0, LINE_Y + top + 5),
        (width * 0.26, LINE_Y + top),
        (width * 0.62, LINE_Y + top * 0.68 + (corner_y - LINE_Y) * 0.3),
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
        (MIDDLE_X - 90, LINE_Y - 70), (MIDDLE_X + 90, LINE_Y - 70), (MIDDLE_X + 90, corner_y),
        (MIDDLE_X + mouth.half_width, corner_y), (MIDDLE_X, LINE_Y + mouth.bottom),
        (MIDDLE_X - mouth.half_width, corner_y), (MIDDLE_X - 90, corner_y),
    ]


def _paint_corners(layer: Layer, mouth: _Round, corner_y: float, corner_down: float) -> None:
    """The small lines at both corners, which go up or down."""
    width = mouth.lips_half_width
    for outward in (-1, 1):
        layer.line([
            (MIDDLE_X + outward * (width * 0.84), corner_y + 0.5, 4.6),
            (MIDDLE_X + outward * (width * 0.86 + 7), corner_y - corner_down, 3.4),
            (MIDDLE_X + outward * (width * 0.86 + 14), corner_y - 1.6 * corner_down, 1),
        ], LIP_LINE)


def _paint_inside(layer: Layer, name: str, mouth: _Round, corner_y: float, inside: np.ndarray) -> None:
    """Her teeth, or her tongue."""
    if mouth.teeth:
        top = LINE_Y + mouth.top
        bottom = top + (mouth.bottom - mouth.top) * mouth.teeth
        left, right = MIDDLE_X - 70, MIDDLE_X + 70
        layer.area([(left, top - 9), (right, top - 9), (right, bottom), (left, bottom)], TEETH, 0.2, inside)
        if mouth.teeth == 1:            # both rows, and where they meet
            meeting = [
                (MIDDLE_X - mouth.half_width, corner_y - 0.5, 2.2), (MIDDLE_X, corner_y + 1, 2.2),
                (MIDDLE_X + mouth.half_width, corner_y - 0.5, 2.2),
            ]
            layer.line(meeting, INK + 40, 0.2, inside)
    elif name == "oh":
        layer.area(ellipse(MIDDLE_X, LINE_Y + mouth.bottom + 3, mouth.half_width * 0.7, 11), TONGUE, 0.5, inside)


def _paint_outline(layer: Layer, lips: np.ndarray) -> None:
    """One line around both lips, thicker below. Its two ends meet in the notch of the upper lip."""
    count = len(lips)
    around = with_widths(np.concatenate([lips, lips[:1]]), [0, 0.3, 0.5, 0.7, 1], [3, 3.4, 6.2, 3.4, 3])
    layer.line(around[np.r_[0:count:6, count]], LIP_LINE)
    layer.line([(*lips[-3], 3), (MIDDLE_X, lips[0][1] + 0.6, 3.6), (*lips[3], 3)], LIP_LINE)
