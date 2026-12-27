# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""What Victor's mouths have in common: the line of his smile, how it sinks when he doesn't smile, and his jaw.

All mouths are drawn smiling. For the ones without a smile the same points are moved: the free corner comes down, the
one that holds the cigarette stays.
"""
from __future__ import annotations

import numpy as np
from numpy.typing import ArrayLike

from ..layer import Layer, picture_grid

# his upper lip, from the free corner to the cigarette. With an open mouth it ends in the cheek, beside the cigarette.
SMILE_WHEN_OPEN = [
    (487, 491, 3.5), (497, 497.5, 6), (510, 506, 7.5), (525, 513, 8), (538, 516.5, 8), (560, 517, 8), (585, 517, 8),
    (599, 515.3, 7.2), (608, 511.5, 6), (616, 505.5, 4), (620, 500.5, 2),
]
SMILE_WHEN_CLOSED = [
    (487, 491, 3.5), (497, 497.5, 6), (510, 506, 7.5), (525, 513, 8), (538, 516.5, 8), (560, 517, 8), (585, 517, 8),
    (598, 515.5, 7.5), (608, 510, 6),
]

GRIM_X = [470, 487, 497, 510, 525, 538, 560, 585, 599, 608, 622]
GRIM_DOWN = [34, 31, 23, 13, 4, -1, -3, -1, 1.5, 3, 4]      # how far down each x goes without the smile
GRIM_RIGHT_X, GRIM_RIGHT = [470, 487, 510, 538], [18, 15, 6, 0]     # and how far to the right

ROUND_MOUTHS = ("oh", "ooh", "w", "r", "ch")

JAW_DROP = {                    # how far his chin sinks with each mouth
    "closed": 0, "teeth": 2, "half": 6, "wide": 10, "oh": 8, "ooh": 3, "fv": 1.5, "l": 5, "small": 3, "n": 3, "ee": 4,
    "th": 5, "big": 16, "w": 2, "r": 3, "ch": 3,
}


def in_mood(points: ArrayLike, smile: bool) -> np.ndarray:
    """The points of a smiling mouth, as they are with or without the smile."""
    result = np.array(points, float)
    if not smile:
        x = result[:, 0].copy()
        result[:, 1] += np.interp(x, GRIM_X, GRIM_DOWN)
        result[:, 0] += np.interp(x, GRIM_RIGHT_X, GRIM_RIGHT)
    return result


def with_jaw(head: Layer, mouth: str) -> Layer:
    """His head with the jaw where it belongs for that mouth. It moves softly, less towards ear and neckerchief."""
    drop = JAW_DROP[mouth]
    if not drop:
        return head.copy()
    x, y = picture_grid()
    return head.bent(0, drop * _eased(y, 516, 585) * _eased(x, 440, 520) * _eased(y, 700, 640))


def _eased(values: np.ndarray, start: float, end: float) -> np.ndarray:
    """0 at the start, 1 at the end, and a soft way between them."""
    share = ((values - start) / (end - start)).clip(0, 1)
    return share * share * (3 - 2 * share)
