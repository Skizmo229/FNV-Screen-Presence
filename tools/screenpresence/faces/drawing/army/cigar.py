# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The soldier's cigar. It sinks a little with his lower lip, and its end hangs lower the further his mouth is open.

The plugin lets it lag behind on a spring; it is drawn for every whole degree that it can hang.
"""
from __future__ import annotations

from typing import NamedTuple

from numpy.typing import ArrayLike

from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, moved
from ..uniformed_mouth import INK
from .mouths import MOUTH, ROUND
from .tones import ASH

LIP_POINT = (430, 626)          # where his lips hold it: it turns around this point
EMBER = (316, 640)              # its end, from which the smoke rises

BODY = [
    (438, 626.5), (427, 620.5), (412, 617.5), (390, 617), (370, 619.5), (349, 622.5), (336, 626), (338, 645),
    (342, 664), (352, 663.5), (366, 660), (382, 654.5), (397, 647), (411, 639.5), (424, 632),
]
BODY_CORNERS = (0, 6, 8)
BODY_LIGHT = [(352, 634, 1.5), (372, 630.5, 4), (394, 627, 4), (412, 625, 1.5)]
ASHES = [
    (338, 625), (328, 629), (317, 635), (310, 643), (309.5, 651), (313, 661), (321, 667.5), (334, 666), (346, 663.5),
    (347, 650), (344, 636),
]
ASHES_EDGE = [
    (338, 624.5, 4), (328, 628.5, 5), (317, 634.5, 5), (310, 643, 5), (309, 651, 5), (313, 661, 5), (321, 667.5, 5),
    (334, 666.5, 5), (346, 664, 4),
]
ASH_LINES = [
    [(327, 630.5, 1.5), (333, 641, 3.6), (335, 653, 3.6), (332, 665, 1.5)],
    [(337, 627, 1.5), (341.5, 640, 3), (343, 653, 3), (341, 664, 1.5)],
]
ASHES_SHADE = ellipse(337, 655, 12, 14)


class Rest(NamedTuple):
    """How a mouth moves the cigar: down by whole points, and how far its end hangs, compared with the original."""

    dy: int
    hang_deg: float


def rest_of(mouth: str, smile: bool) -> Rest:
    """Where the cigar is with this mouth."""
    drop = ROUND[mouth].drop * 0.8 if mouth in ROUND else MOUTH[mouth].drop
    return Rest(round(0.10 * drop), 0.17 * drop - (4 if smile else 0))


def draw_cigar(hang_deg: float, dy: float = 0) -> Layer:
    """The cigar by itself."""
    def placed(points: ArrayLike) -> ArrayLike:
        """Points of the cigar as it lies in the original, where they are now."""
        return moved(points, 0, dy, -hang_deg, LIP_POINT)

    cigar = Layer()
    ashes = placed(curve(ASHES, closed=True))
    cigar.area(ashes, ASH)
    cigar.area(placed(ASHES_SHADE), ASH - 44, 4, mask_of(ashes))
    cigar.lines([placed(line) for line in ASH_LINES], INK + 20)
    cigar.line(placed(ASHES_EDGE))
    cigar.area(placed(curve(BODY, closed=True, corners=BODY_CORNERS)), INK)
    return cigar.line(placed(BODY_LIGHT), 62, 0.8)
