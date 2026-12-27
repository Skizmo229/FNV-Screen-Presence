# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Yes Man's round mouths: "oh", "ooh", "w", "r" and "ch". Of his grin only the ends are left beside them."""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import ellipse, oval
from .grin import paint_dimples
from .lines import INK, MIDDLE_X, TONGUE


class _Round(NamedTuple):
    """The measures of a round mouth."""

    half_width: float
    half_height: float
    y: float                    # of its middle
    beside: float               # how far from the middle the rest of his grin is
    power: float = 1            # how round it is; see shapes.oval


ROUND = {
    "oh": _Round(64, 61, 662, 158),
    "ooh": _Round(43, 38, 650, 146),
    "w": _Round(30, 23, 645, 138),
    "r": _Round(76, 33, 646, 164, 0.9),
    "ch": _Round(92, 40, 648, 172, 0.72),
}
# what is left of his grin on each side, from its outer end: how far from `beside`, how high, how wide
REST_OF_GRIN = [(0, 566, 2.5), (0, 580, 8), (-6, 596, 9), (-19, 609, 6), (-36, 616, 1.5)]
REST_OF_FROWN = [(-40, 622, 1.5), (-27, 628, 6), (-17, 641, 7.5), (-14, 657, 1.5)]


def _outline(mouth: _Round, larger: float) -> np.ndarray:
    """The outline of the opening, or of one that is larger on all sides."""
    width, height = mouth.half_width + larger, mouth.half_height + larger
    return oval(MIDDLE_X, mouth.y, width, height, power=mouth.power)


def draw_round_mouth(name: str, smile: bool) -> Layer:
    """A round mouth with what is left of his grin or frown beside it."""
    layer = Layer()
    mouth = ROUND[name]
    if name == "ch":
        _paint_clenched(layer, mouth)
    else:
        _paint_open(layer, name, mouth)
    for outward in (-1, 1):
        layer.line([
            (MIDDLE_X + outward * (mouth.beside + dx), y, width)
            for dx, y, width in (REST_OF_GRIN if smile else REST_OF_FROWN)
        ], INK)
    if smile:
        paint_dimples(layer, mouth.beside, 555, 0.8)
    y = mouth.y + mouth.half_height
    layer.line([
        (MIDDLE_X - 26, y + 18, 1.5), (MIDDLE_X - 11, y + 22.5, 5.5), (MIDDLE_X + 11, y + 22.5, 5.5),
        (MIDDLE_X + 26, y + 18, 1.5),
    ], INK)
    return layer


def _paint_clenched(layer: Layer, mouth: _Round) -> None:
    """The line around his teeth, and the one where both rows meet."""
    is_tooth = mask_of(_outline(mouth, -5))
    ink = mask_of(_outline(mouth, 4)) * (1 - is_tooth)
    left, right = MIDDLE_X - mouth.half_width, MIDDLE_X + mouth.half_width
    meeting = [(left, mouth.y - 1, 4), (MIDDLE_X, mouth.y + 2, 5), (right, mouth.y - 1, 4)]
    layer.fill(np.maximum(ink, Layer().line(meeting, 1, 0, is_tooth).cover), INK)


def _paint_open(layer: Layer, name: str, mouth: _Round) -> None:
    """The dark opening, with tongue and upper teeth where they are seen."""
    layer.fill(mask_of(_outline(mouth, 4)), INK)
    y, half_height = mouth.y, mouth.half_height
    if name == "oh":
        tongue = ellipse(MIDDLE_X, y + half_height - 4, mouth.half_width * 0.56, 19)
        layer.area(tongue, TONGUE, 0.3, mask_of(_outline(mouth, -6)))
    if name in ("oh", "r"):     # the wall is seen through his teeth
        side, middle = (0.52, 0.46) if name == "oh" else (0.1, 0)
        above = [
            (MIDDLE_X - 200, y - half_height - 20), (MIDDLE_X + 200, y - half_height - 20),
            (MIDDLE_X + 200, y - half_height * side), (MIDDLE_X, y - half_height * middle),
            (MIDDLE_X - 200, y - half_height * side),
        ]
        layer.cut(mask_of(_outline(mouth, -5)) * mask_of(above))
