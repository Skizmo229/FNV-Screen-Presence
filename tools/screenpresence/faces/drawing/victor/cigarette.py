# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Victor's cigarette. It rests on his lower lip, goes along with it, and hangs lower the further his mouth is open.

It lies between the mouth and the upper lip, so that lip is drawn once more in front of it. The plugin lets the
cigarette lag behind on a soft spring; it is drawn for every whole degree that it can hang.
"""
from __future__ import annotations

from typing import NamedTuple

import numpy as np
from numpy.typing import ArrayLike

from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, joined, moved
from .lips import ROUND_MOUTHS, SMILE_WHEN_OPEN, in_mood
from .tones import HAT

LIP_POINT = (604, 514.5)        # where a closed mouth holds it; it turns around this point
EMBER = (703, 519)              # its glowing end, from which the smoke rises
HOLDS = ("shut", "edge", "deep")    # his lips are shut around it, or open and show more or less of its end
DEEP_MOUTHS = ("wide", "big", "oh", "ooh", "r", "w")

PAPER = HAT
GRIM_LOWER, GRIM_HANG_DEG = 3.5, 5      # how much lower it sits and how much more it hangs without the smile


class _LipContact(NamedTuple):
    """Where the cigarette rests on the lower lip, and how far it hangs."""

    x: float
    y: float
    hang_deg: float


CONTACTS = {
    "closed": _LipContact(604, 514.5, 0),
    "teeth": _LipContact(599, 522, 3),
    "half": _LipContact(596, 528, 6),
    "wide": _LipContact(592.5, 537.5, 12),
    "oh": _LipContact(587.5, 545, 9),
    "ooh": _LipContact(586, 535, 4),
    "fv": _LipContact(600, 521, 2),
    "l": _LipContact(596, 528, 6),
    "small": _LipContact(598, 524, 4),
    "n": _LipContact(598, 525, 4),
    "ee": _LipContact(597, 527, 5),
    "th": _LipContact(596.5, 527.5, 5),
    "big": _LipContact(593.5, 543, 15),
    "w": _LipContact(584, 531, 2),
    "r": _LipContact(589.5, 535, 4),
    "ch": _LipContact(594, 536, 5),
}

# the cigarette as it lies in a closed mouth
END_IN_CLOSED_MOUTH = [(603, 511), (607, 504.5), (617, 502.5)]
BODY = [
    (650, 505.5), (690, 512.5), (700, 515), (704.5, 520), (704, 530), (699.5, 537), (690, 536), (650, 526),
    (612, 516.5),
]
ASH = [(682, 512), (697, 514.5), (704, 521), (703.5, 530), (699, 536), (688, 534.5), (680, 531), (677.5, 521)]
ASH_LIGHT = ellipse(693, 522, 6, 4, 10)
ASH_EDGE = [(684, 512, 3.5), (678.5, 520, 5), (679.5, 530, 4.5), (686, 535.5, 3)]
EDGE = [
    (625, 519, 6.3), (650, 526, 6.8), (690, 537, 7), (698.5, 538.5, 7), (704.5, 532, 7), (705.5, 520.5, 7),
    (699.5, 513.5, 7), (688, 510.7, 7), (650, 503.7, 6.8), (628, 501, 6),
]


class Rest(NamedTuple):
    """How a mouth moves the cigarette: by whole points, and how far it hangs."""

    dx: int
    dy: int
    hang_deg: float


def rest_of(mouth: str, smile: bool) -> Rest:
    """Where the cigarette is with this mouth."""
    contact = CONTACTS[mouth]
    lower = 0 if smile or mouth in ROUND_MOUTHS else GRIM_LOWER
    return Rest(
        int(np.floor(contact.x - LIP_POINT[0] + 0.5)),
        int(np.floor(contact.y - LIP_POINT[1] + lower + 0.5)),
        contact.hang_deg + (0 if smile else GRIM_HANG_DEG),
    )


def hold_of(mouth: str) -> str:
    """How his lips hold it: one of HOLDS."""
    if mouth == "closed":
        return "shut"
    return "deep" if mouth in DEEP_MOUTHS else "edge"


def draw_cigarette(hold: str, hang_deg: float, dx: float = 0, dy: float = 0) -> Layer:
    """The cigarette by itself, turned so many degrees and moved."""
    def placed(points: ArrayLike) -> np.ndarray:
        """Points of the cigarette as it lies in a closed mouth, where they are now."""
        return moved(points, dx, dy, hang_deg, LIP_POINT)

    is_shut = hold == "shut"
    hidden = 0 if hold == "deep" else 6     # so much of its end is behind his lip
    end = [(590.5 + hidden, 512 + hidden / 5), (591.5 + hidden, 500.5), (617, 502.5)]
    if is_shut:
        end = END_IN_CLOSED_MOUTH
    layer = Layer()
    layer.area(placed(curve(end + BODY, closed=True, corners=(0,) if is_shut else (0, 1))), PAPER)
    layer.area(placed(curve(ASH, closed=True)), 45)
    layer.area(placed(ASH_LIGHT), 56, 1.5)
    layer.line(placed(ASH_EDGE))
    if is_shut:
        layer.line(placed([(605, 514.5, 5)] + EDGE))
        return layer
    low, high = (590.5 + hidden, 511.5 + hidden / 5, 5), 591.5 + hidden
    layer.line(placed([low, (606, 514.7, 5.8)] + EDGE + [(610, 499.7, 5.8), (high, 498.9, 5)]))
    layer.line(placed([(high, 499, 5), low]))
    return layer


def draw_lip_in_front(head: Layer, mouth: str, smile: bool) -> Layer | None:
    """What lies in front of the cigarette: his upper lip and the face above it. None for a round mouth.

    head: his head with that mouth painted on it.
    """
    if mouth in ROUND_MOUTHS:
        return None
    if mouth == "closed":
        return Layer().line(_closed_lip(rest_of(mouth, smile).dy))
    edge = in_mood(curve(SMILE_WHEN_OPEN)[:, :2], smile)
    edge = edge[(edge[:, 0] > 550) & (edge[:, 1] > 502)]
    front = head.only(mask_of(joined(edge, [(edge[-1][0], 460), (550, 460)])))
    return front.line(in_mood(SMILE_WHEN_OPEN[6:], smile))


def _closed_lip(lower: float) -> list[tuple[float, float, float]]:
    """The bow of the upper lip over the cigarette, as a brush line. lower: how much further down it is."""
    return [
        (596, 516.5 + lower / 3, 7), (602, 509 + lower, 6.8), (608, 501 + lower, 6.3), (615, 496.5 + lower, 6),
        (621, 497 + lower, 5.8), (626, 501 + lower, 4.5),
    ]
