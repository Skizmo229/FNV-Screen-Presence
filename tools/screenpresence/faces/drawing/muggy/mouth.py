# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Muggy's mouths under the line of his smile. The round ones are in round_mouth.py.

They are drawn upright around (0, 0) and then turned as the cup is. He never shows two rows of teeth, only his two big
ones (chosen after trying both): for "s", "t" and "ee" those reach down to his lower lip.
"""
from __future__ import annotations

from typing import NamedTuple

import numpy as np
from numpy.typing import ArrayLike

from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, even_stroke, joined, mirrored, moved, with_widths
from .round_mouth import ROUND, draw_round_mouth
from .tones import INK, TEETH, TONGUE

MOUTH_AT, MOUTH_TURN_DEG = (525, 619), 16.5     # where the middle of his mouth is on the cup, and how it is turned
SMILE_X = 116                   # half his smile
LEAST_FROWN_X = 66
TOOTH_WIDTH = 27


class _Mouth(NamedTuple):
    """The measures of a mouth, before it is turned as the cup is."""

    lip_y: float                # how low the middle of his upper lip is
    half_width: float           # of the opening under it
    depth: float
    teeth: float                # how far down his two teeth reach
    tongue: float               # how much of it is seen


MOUTH = {
    "closed": _Mouth(57, 0, 0, 0, 0),
    "small": _Mouth(55, 45, 25, 18, 0),
    "half": _Mouth(57, 57, 46, 27, 0.5),
    "wide": _Mouth(58, 67, 66, 32, 0.8),
    "big": _Mouth(58, 74, 84, 35, 1),
    "teeth": _Mouth(56, 58, 26, 21.5, 0),
    "ee": _Mouth(57, 80, 33, 28, 0),
    "n": _Mouth(55, 46, 29, 14, 0),
    "l": _Mouth(56, 54, 42, 15, 0),
    "th": _Mouth(56, 53, 33, 15, 0),
    "fv": _Mouth(56, 50, 14, 22, 0),
}
# how wide a mouth is at each share of its depth
BOWL = [(0, 1.0), (0.2, 0.96), (0.42, 0.87), (0.62, 0.74), (0.8, 0.55), (0.93, 0.32), (1, 0)]


def on_cup(points: ArrayLike) -> np.ndarray:
    """From the upright mouth to where it is on the cup; widths stay as they are."""
    return moved(points, *MOUTH_AT, MOUTH_TURN_DEG)


def draw_mouth(name: str, smile: bool) -> Layer:
    """His mouth with that name, smiling or not."""
    layer = Layer()
    if name in ROUND:
        draw_round_mouth(layer, name, smile, on_cup)
        return layer
    mouth = MOUTH[name]
    line = _smile_line(mouth.lip_y) if smile else _frown_line(max(mouth.half_width + 13, LEAST_FROWN_X))
    if name != "closed":
        _paint_open(layer, name, line)
    if smile:
        widths = [2, 6, 7, 7.5, 7, 6, 2]
    else:
        widths = [1.5, 5.5, 7, 7.5, 7, 5.5, 1.5]
    layer.line(on_cup(with_widths(line[::5], [0, 0.08, 0.3, 0.5, 0.7, 0.92, 1], widths)), INK)
    if smile:
        _paint_dimples(layer)
    if name != "fv":                # the shadow of his lower lip
        y = mouth.lip_y + mouth.depth
        layer.line(on_cup([(-20, y + 14, 1.5), (-9, y + 18.5, 5), (4, y + 19, 5), (16, y + 14.5, 1.5)]), INK)
    return layer


def _both_halves(half: list[tuple[float, float]], middle_y: float) -> np.ndarray:
    """A line from the left to the right, from its left half: (how far from the middle, y), from its end on."""
    return curve([*((-x, y) for x, y in half), (0, middle_y), *half[::-1]])


def _smile_line(lip_y: float) -> np.ndarray:
    """The line of his smile, whose lowest point is there."""
    x = SMILE_X
    return _both_halves([
        (x, 0), (x * 0.92, 13), (x * 0.79, 0.52 * lip_y), (x * 0.57, 0.77 * lip_y), (x * 0.3, 0.945 * lip_y),
    ], lip_y)


def _frown_line(half_width: float) -> np.ndarray:
    """The line without a smile: it is as wide as the opening needs."""
    x = half_width
    return _both_halves([(x, 62), (x * 0.93, 53), (x * 0.76, 45), (x * 0.5, 40.5), (x * 0.25, 39)], 38.5)


def _paint_dimples(layer: Layer) -> None:
    """The dimples at both ends of his smile."""
    x = SMILE_X
    layer.line(on_cup([(-x - 27, 16, 1.5), (-x - 12, 3, 5), (-x + 4, -4, 6), (-x + 21, -8, 1.5)]), INK)
    layer.line(on_cup([(x - 9, -2, 1.5), (x + 1, 0, 5), (x + 10, 7, 5.5), (x + 17, 19, 1.5)]), INK)


def _paint_open(layer: Layer, name: str, line: np.ndarray) -> None:
    """The opening under the line of his lip, with teeth and tongue."""
    mouth = MOUTH[name]
    half_width, depth = mouth.half_width, mouth.depth
    upper_edge = line[np.abs(line[:, 0]) <= half_width]
    right_y, bottom_y = upper_edge[-1, 1], np.interp(0, *upper_edge.T) + depth
    right_side = [(half_width * wide, right_y + (bottom_y - right_y) * deep) for deep, wide in BOWL]
    lower_edge = curve(joined(right_side, mirrored(right_side, 0)[-2::-1]))
    inside = mask_of(on_cup(joined(upper_edge, lower_edge)))
    layer.fill(inside, INK)
    if mouth.tongue:
        height = 0.3 * depth * mouth.tongue
        tongue = ellipse(-half_width * 0.12, bottom_y - height * 0.35, half_width * 0.42, height)
        middle = (0, bottom_y - depth * 0.5)        # a dark edge stays around the tongue
        smaller = mask_of(on_cup(np.array(middle) + (lower_edge - middle) * 0.86)) * inside
        layer.area(on_cup(tongue), TONGUE, 0.4, smaller)
    if name in ("l", "n", "th"):    # his tongue at his upper teeth
        high, tall = (0.36, 0.26) if name == "th" else (0.42, 0.3)
        layer.area(on_cup(ellipse(0, bottom_y - depth * high, half_width * 0.5, depth * tall)), TONGUE, 0.4, inside)
    _paint_two_teeth(layer, line, min(TOOTH_WIDTH, half_width * 0.42), mouth.teeth, has_outline=name == "fv")


def _paint_two_teeth(layer: Layer, line: np.ndarray, width: float, reach: float, has_outline: bool) -> None:
    """His two big teeth, side by side under the line of his lip."""
    left_tooth = (-width, -width + 0.5, -0.5 * width, -0.8, 0)
    right_tooth = (0, 0.8, 0.5 * width, width - 0.5, width)
    for x in (left_tooth, right_tooth):
        y = np.interp(x, *line.T)
        (left, *_, middle, _, right), (left_y, _, middle_y, _, right_y) = x, y
        edge = curve([
            (left + 0.8, left_y), (left + 1.8, left_y + reach * 0.75), (left + 5, left_y + reach * 0.97),
            (middle, middle_y + reach),
            (right - 5, right_y + reach * 0.97), (right - 1.8, right_y + reach * 0.75), (right - 0.8, right_y),
        ])
        layer.area(on_cup(joined(edge, [(right - 0.8, right_y - 3), (left + 0.8, left_y - 3)])), TEETH)
        if has_outline:             # they are in front of his lip
            layer.line(even_stroke(on_cup(edge)[::3], 3.6), INK)
    y = np.interp(0, *line.T)
    layer.line(on_cup([(0, y, 3), (0, y + reach * 0.9, 2.6)]), INK)
