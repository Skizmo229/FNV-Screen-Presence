# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Muggy's round mouths: "oh", "ooh", "w", "r" and "ch". As the others, they are drawn upright around x = 0."""
from __future__ import annotations

from collections.abc import Callable
from typing import NamedTuple

import numpy as np
from numpy.typing import ArrayLike

from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, joined, oval
from .tones import INK, TEETH, TONGUE

HALF_LINE = 3.5                 # half the width of the line around it
TOOTH_WIDTH, CLENCHED_TOOTH_WIDTH = 15, 25


class _Round(NamedTuple):
    """The measures of a round opening."""

    half_width: float
    half_height: float
    y: float                    # of its middle
    power: float = 1            # how round it is; see shapes.oval


ROUND = {
    "oh": _Round(34, 37, 76),
    "ooh": _Round(24, 23, 68),
    "w": _Round(17, 14, 65),
    "r": _Round(41, 20, 66, 0.9),
    "ch": _Round(47, 23, 67, 0.72),
}


def draw_round_mouth(layer: Layer, name: str, smile: bool, on_cup: Callable[[ArrayLike], np.ndarray]) -> None:
    """Paints it, with what is left of his smile beside it. on_cup: brings upright points to their place."""
    mouth = ROUND[name]
    half_width, half_height, y, power = mouth

    def outline(larger: float) -> np.ndarray:
        """The outline of the opening on the cup, or of one that is larger on all sides."""
        return on_cup(oval(0, y, half_width + larger, half_height + larger, power=power))

    layer.fill(mask_of(outline(HALF_LINE)), INK)
    inside = mask_of(outline(-HALF_LINE))
    if name == "oh":
        layer.area(on_cup(ellipse(-2, y + half_height - 3, half_width * 0.62, 11)), TONGUE, 0.4, inside)
    for tooth in _teeth(name, mouth):
        layer.area(on_cup(tooth), TEETH, 0, inside)

    x = max(half_width + 26, 60)
    ends = [(0, 34, 2), (-4, 47, 5.5), (-14, 58, 1.5)] if smile else [(-8, 52, 1.5), (-2, 61, 5), (0, 74, 1.5)]
    for outward in (-1, 1):
        layer.line(on_cup([(outward * (x + dx), end_y, width) for dx, end_y, width in ends]), INK)
    low = y + half_height
    layer.line(on_cup([(-14, low + 13, 1.5), (-5, low + 16.5, 4.5), (5, low + 16.5, 4.5), (14, low + 13, 1.5)]), INK)


def _teeth(name: str, mouth: _Round) -> list[np.ndarray]:
    """The outlines of his two teeth, if they are seen: for "ch" they fill the opening."""
    top = mouth.y - mouth.half_height
    if name == "ch":
        bottom = mouth.y + mouth.half_height - 3
        return [_long_tooth(left + 1.3, left + CLENCHED_TOOTH_WIDTH - 1.3, mouth.y, top - 6, bottom)
                for left in (-CLENCHED_TOOTH_WIDTH, 0)]
    if name not in ("oh", "r"):
        return []
    bottom = top + (18 if name == "oh" else 13)
    return [
        np.array([
            (left + 0.8, top - 6), (left + 14.2, top - 6), (left + 13.8, bottom - 3), (left + 11, bottom),
            (left + 4, bottom), (left + 1.2, bottom - 3),
        ])
        for left in (-TOOTH_WIDTH, 0)
    ]


def _long_tooth(left: float, right: float, middle_y: float, top: float, bottom: float) -> np.ndarray:
    """The outline of a tooth that is open at the top."""
    edge = curve([
        (left, middle_y), (left + 1, bottom - 8), (left + 5, bottom - 1), ((left + right) / 2, bottom),
        (right - 5, bottom - 1), (right - 1, bottom - 8), (right, middle_y),
    ])
    return joined(edge, [(right, top), (left, top)])
