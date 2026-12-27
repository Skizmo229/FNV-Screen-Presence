# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Victor's brows. They are heavy shapes, not lines, and are moved and turned as a whole."""
from __future__ import annotations

from typing import NamedTuple

from ...acting.vocabulary import Brow
from ..layer import BLACK, Layer
from ..shapes import curve, moved

TURN_DEG = 10                   # of one step of a brow's turn; more turns lift the outer end


class _BrowShape(NamedTuple):
    """The drawing of a brow, and how it turns."""

    outline: list[tuple[float, float]]
    corners: tuple[int, ...]            # positions in the outline
    middle: tuple[float, float]         # it turns around this point
    direction: int                      # the way it turns to look angrier


LEFT_BROW = _BrowShape(
    [
        (447, 341), (453, 333), (464, 326), (478, 319.5), (490, 317.5), (498, 321), (508, 331), (522, 345),
        (538, 358), (556, 372.5), (548, 377), (540, 380), (531, 379.5), (516, 371), (504, 362), (491, 349.5),
        (482, 350.5), (470, 357), (461, 364), (454, 373), (448, 367), (445.5, 358), (447, 349),
    ],
    corners=(9, 15, 19),
    middle=(500, 350),
    direction=1,
)
RIGHT_BROW = _BrowShape(
    [
        (595, 372), (600, 368.5), (612, 367.5), (628, 366), (645, 360.5), (656, 357), (662, 361), (662.5, 372),
        (659, 385), (652, 397), (642, 408), (645, 396), (648.5, 385), (646, 381.5), (632, 387), (618, 392), (604, 393),
        (597, 389), (594.5, 381),
    ],
    corners=(0, 10, 13),
    middle=(625, 377),
    direction=-1,
)
BROWS = (LEFT_BROW, RIGHT_BROW)


def draw_brow(side: int, brow: Brow) -> Layer:
    """One of his brows."""
    shape = BROWS[side]
    outline = curve(shape.outline, closed=True, corners=shape.corners)
    return Layer().area(moved(outline, 0, -brow.up, brow.turn * TURN_DEG * shape.direction, shape.middle), BLACK)
