# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The line of Yes Man's mouth: his grin from hook to hook with a dimple over each end, or a frown."""
from __future__ import annotations

import numpy as np

from ..layer import Layer
from ..shapes import curve
from .lines import INK, MIDDLE_X

HOOK_X = 226                    # how far from the middle his grin ends, under the dimples
WIDEST_GRIN_Y = 603             # where the middle of his lip is in the game's picture
DIMPLE = [(-26, 10, 1), (-13, 4, 5), (2, 1.8, 7), (15, 5.5, 5.5), (27, 13, 1)]      # from its middle on


def _both_halves(half: list[tuple[float, float]], middle_y: float) -> np.ndarray:
    """A line from the left to the right, from its left half: (how far from the middle, y), from its end on."""
    left = [(MIDDLE_X - x, y) for x, y in half]
    right = [(MIDDLE_X + x, y) for x, y in half[::-1]]
    return curve([*left, (MIDDLE_X, middle_y), *right])


def grin_line(middle_y: float) -> np.ndarray:
    """His grin, whose lowest point is there. The less it hangs, the flatter it is."""
    lower = middle_y - WIDEST_GRIN_Y
    return _both_halves([
        (HOOK_X, 543), (HOOK_X - 0.5, 556), (HOOK_X - 5, 571), (HOOK_X - 15, 584 + 0.05 * lower),
        (HOOK_X - 32, 591 + 0.19 * lower), (150, 596 + 0.54 * lower), (76, 600 + 0.9 * lower),
    ], middle_y)


def frown_line(middle_y: float, half_width: float = 150, fall: float = 25) -> np.ndarray:
    """The line without a smile. fall: how far down its ends are."""
    return _both_halves([
        (half_width, middle_y + fall), (half_width - 9, middle_y + 0.52 * fall),
        (half_width - 27, middle_y + 0.2 * fall), (half_width - 58, middle_y + 1), (half_width * 0.3, middle_y),
    ], middle_y - 0.5)


def paint_dimples(layer: Layer, x: float, y: float = 530, size: float = 1.0) -> None:
    """A dimple on both sides, so far from the middle."""
    for outward in (-1, 1):
        layer.line([
            (MIDDLE_X + outward * (x + 1 + dx * size), y + dy * size, width * size) for dx, dy, width in DIMPLE
        ], INK)
