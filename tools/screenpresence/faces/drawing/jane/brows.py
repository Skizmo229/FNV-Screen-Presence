# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Jane's brows: thin lines that turn as a whole, and bend when she is sad."""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ...acting.vocabulary import Brow
from ..layer import Layer
from ..shapes import moved
from .tones import INK

TURNS_DEG = {-2: -20, -1: -10, 0: -4, 1: 1, 2: 6}       # five ways to hold a brow: from sorrow to anger
RAISED = 3                      # how far up both are to begin with, against the game's picture
LENGTH = 66
MOST_BENT_FROM_DEG = -7         # beyond this turn, sorrow lifts mostly the inner end


class _BrowLine(NamedTuple):
    """The drawing of a brow, from the left to the right."""

    line: list[tuple[float, float, float]]
    middle: tuple[float, float]             # it turns around this point
    outer_x: float                          # its end at the temple
    direction: int                          # the way it turns to look angrier


LEFT_BROW = _BrowLine(
    [(393, 438.5, 5), (409, 442.5, 8.5), (424, 449.5, 9), (438, 459, 8), (449, 468.5, 5.5), (458, 478.5, 1.5)],
    middle=(428, 456), outer_x=393, direction=1,
)
RIGHT_BROW = _BrowLine(
    [
        (517, 478.5, 1.5), (526, 470, 5), (540, 460.5, 8), (556, 452, 9), (572, 444.5, 8.5), (587, 439, 7.5),
        (600, 438, 6), (612, 443.5, 4.5), (625, 456, 1.5),
    ],
    middle=(566, 456), outer_x=625, direction=-1,
)
BROWS = (LEFT_BROW, RIGHT_BROW)


def draw_brow(side: int, brow: Brow) -> Layer:
    """One of her brows."""
    shape = BROWS[side]
    turn = TURNS_DEG[brow.turn]
    bend = min(turn - MOST_BENT_FROM_DEG, 0)
    line = np.array(shape.line, float)
    inward = (np.abs(line[:, 0] - shape.outer_x) / LENGTH).clip(0, 1)       # 0 at her temple, 1 at her nose
    line[:, 1] += 1.25 * bend * inward ** 1.6
    turned = moved(line, 0, -brow.up - RAISED, (turn - bend) * shape.direction, shape.middle)
    return Layer().line(turned, INK + 6)
