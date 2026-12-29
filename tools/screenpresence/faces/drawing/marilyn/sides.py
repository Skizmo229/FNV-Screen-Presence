# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""From one side of Marilyn to the other: she is drawn for the left side of the picture and turned over."""
from __future__ import annotations

from collections.abc import Callable

import numpy as np
from numpy.typing import ArrayLike

from ..drawn_face import LEFT, RIGHT
from ..shapes import mirrored

AXIS_X = 511                # she is the same to the left and to the right of this line

Placing = Callable[[ArrayLike], np.ndarray]     # takes points of the left side to where they belong


def on_left(points: ArrayLike) -> np.ndarray:
    """The points where they are written."""
    return np.array(points, float)


def on_right(points: ArrayLike) -> np.ndarray:
    """The same points on her other side."""
    return mirrored(points, AXIS_X)


PLACINGS: dict[int, Placing] = {LEFT: on_left, RIGHT: on_right}
