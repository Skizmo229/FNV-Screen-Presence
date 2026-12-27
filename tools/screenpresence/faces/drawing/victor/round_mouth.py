# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Victor's round mouths: "oh", "ooh", "w", "r", and the nearly square one for "ch". The line of his smile is gone;
only a fold in the cheek is left of it."""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ..layer import BLACK, Layer, mask_of
from ..shapes import ellipse, moved, oval
from .tones import MOUTH_DARK, SKIN_LIGHT, TEETH, TONGUE

TURN_DEG = -6                   # his mouth is a little higher on the right
OUTLINE_POINTS = 96
LINE_OUTSIDE, LINE_INSIDE = 3.2, 2.8        # how far the line around it reaches to both sides of the opening
CHEEK_FOLD = [(490, 492, 3), (499, 499, 5.5), (508, 506, 5), (513, 510, 2.5)]
GAPS_BETWEEN_TEETH = (-17, -6, 5, 16)


class _Round(NamedTuple):
    """An opening: its middle, half its width and half its height, and how round it is (see shapes.oval)."""

    x: float
    y: float
    half_width: float
    half_height: float
    power: float = 1


ROUND = {
    "oh": _Round(568, 532, 26, 19.5),
    "ooh": _Round(572, 527, 18, 12),
    "w": _Round(575, 526, 12.5, 8),
    "r": _Round(567, 528, 25, 12.5),
    "ch": _Round(565, 527, 31, 14.5, 0.62),
}


def _outline(mouth: _Round, larger: float) -> np.ndarray:
    """The outline of the opening, or of one that is larger on all sides."""
    width, height = mouth.half_width + larger, mouth.half_height + larger
    upright = oval(0, 0, width, height, power=mouth.power, points=OUTLINE_POINTS)
    return moved(upright, mouth.x, mouth.y, TURN_DEG)


def paint_round_mouth(head: Layer, name: str, smile: bool) -> None:
    """Paints it on his head."""
    if smile:
        head.line(CHEEK_FOLD)
    mouth = ROUND[name]
    is_smallest = name == "w"
    opening = mask_of(_outline(mouth, 0))
    # his lips: the skin around it is a little lighter
    head.area(_outline(mouth, 7 if is_smallest else 5), SKIN_LIGHT, 1.0, strength=0.7)
    head.fill(opening, TEETH if name == "ch" else MOUTH_DARK)
    _paint_inside(head, name, mouth, opening)
    around = 1 - mask_of(_outline(mouth, -2 if is_smallest else -LINE_INSIDE))
    head.area(_outline(mouth, LINE_OUTSIDE), BLACK, 0, around)

    x, y, half_width, half_height, _ = mouth
    if name in ("ooh", "w"):    # a crease beside the pursed lips
        left = x - half_width
        head.line([(left - 8, y - 8, 1.5), (left - 11.5, y - 1, 3.8), (left - 9.5, y + 7, 1.5)])
    low = y + half_height
    head.line([(x - 13, low + 10, 2), (x, low + 12.5, 4.5), (x + 13, low + 9.5, 2)])


def _paint_inside(head: Layer, name: str, mouth: _Round, opening: np.ndarray) -> None:
    """Teeth and tongue."""
    x, y, half_width, half_height, _ = mouth
    if name == "oh":
        head.area(ellipse(x - 1, y + half_height + 1, half_width * 0.68, 9), TONGUE, 0.5, opening)
        head.area(ellipse(x + 1, y - half_height - 1, half_width * 0.72, 8), TEETH, 0, opening)
    elif name == "r":
        head.area(ellipse(x - 2, y + half_height + 1, half_width * 0.7, 8), TONGUE, 0.5, opening)
        head.area(ellipse(x + 1, y - half_height - 1, half_width * 0.8, 7.5), TEETH, 0, opening)
    elif name == "ch":          # his teeth meet
        meeting = [(-half_width, 1.5, 2.4), (0, 2.5, 3), (half_width, 1.5, 2.4)]
        head.line(moved(meeting, x, y, TURN_DEG), 20, 0, opening)
        for gap in GAPS_BETWEEN_TEETH:
            line = [(gap, -half_height, 1.2), (gap, half_height, 1.2)]
            head.line(moved(line, x, y, TURN_DEG), 55, 0.3, opening, strength=0.7)
