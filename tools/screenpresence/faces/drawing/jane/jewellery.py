# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The flower in Jane's hair, and her earrings. Each earring is a part by itself, so that the plugin can swing it."""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ..drawn_face import Point
from ..layer import Layer, mask_of
from ..shapes import closed_stroke, curve, ellipse, even_stroke
from .tones import INK, PEARL, PETAL, PETAL_SHADE

# from the back to the front
PETALS = [
    [
        (716, 498), (722, 470), (738, 451), (757, 441), (778, 436.5), (799, 437), (808.5, 445), (804, 455.5),
        (797, 462.5), (804.5, 470), (809.5, 481), (804.5, 491.5), (792, 497), (776, 499.5), (752, 505), (732, 508),
    ],
    [
        (716, 494), (738, 490), (758, 493), (773, 502), (778.5, 515), (774, 527), (762, 533), (747, 532), (733, 527),
        (720, 514),
    ],
    [
        (735, 486), (727, 500), (706, 503), (697, 492), (694, 474), (701, 454), (711, 435), (722, 417), (734, 405),
        (746, 400.5), (757, 404), (763.5, 416), (764, 430), (757, 445), (748, 462),
    ],
    [
        (708, 488), (726, 494), (737, 508), (738, 525), (735, 541), (727, 551.5), (712, 554.5), (698, 551.5),
        (689.5, 541), (686.5, 526), (692, 508),
    ],
    [
        (727, 477), (732, 492), (722, 505), (706, 512), (690, 522), (679, 526), (671.5, 519), (672.5, 508.5),
        (667.5, 498), (669, 484), (676, 473), (689, 467.5), (707, 468),
    ],
]
PETAL_FOLDS = [
    [(744, 478, 1), (761, 465, 3), (777, 452, 3), (791, 445, 1)],
    [(752, 487, 1), (770, 484, 2.5), (791, 482, 1)],
    [(724, 470, 1), (731, 448, 3), (740, 427, 3), (747, 412, 1)],
    [(742, 505, 1), (754, 511, 2.8), (767, 519, 1)],
    [(716, 514, 1), (714, 528, 2.8), (711, 544, 1)],
    [(710, 488, 1), (693, 490, 2.8), (677, 496, 1)],
]
FLOWER_MIDDLE = (720, 489)
STAMENS = [(720, 485, 4), (714.5, 490, 3.4), (725.5, 490, 3.4), (718, 495, 3), (723.5, 483, 2.6)]   # x, y, radius

LEFT_EARRING = [
    (331, 545), (335.5, 556), (339.5, 570), (340.5, 584), (338, 598), (331.5, 611), (322, 619), (314, 611), (311, 597),
    (313, 581), (318.5, 565), (325, 553),
]
RIGHT_EARRING = [
    (645, 545), (651, 554), (657.5, 567), (662, 582), (663.5, 597), (660, 611), (652.5, 619), (643.5, 611),
    (637.5, 598), (635.5, 584), (636.5, 569), (640.5, 555),
]
LEFT_HOOK, RIGHT_HOOK = (331, 540), (645, 540)


class Earring(NamedTuple):
    """An earring, and the point it hangs from."""

    layer: Layer
    hook: Point


def draw_earrings() -> tuple[Earring, Earring]:
    """The left one and the right one, hanging straight down."""
    return Earring(_draw_earring(LEFT_EARRING), LEFT_HOOK), Earring(_draw_earring(RIGHT_EARRING), RIGHT_HOOK)


def _draw_earring(points: list[Point]) -> Layer:
    """One earring, a pearl in the shape of a drop."""
    outline = curve(points, closed=True, corners=(0,))
    inside = mask_of(outline)
    pearl = Layer().area(outline, PEARL)
    x, y = np.mean(points, 0)
    pearl.area(ellipse(x + 7, y + 12, 9, 26, 8), 196, 4, inside)        # its shaded side
    pearl.area(ellipse(x - 3.5, y + 6, 3, 9, 8), 255, 1, inside)        # its shine
    return pearl.line(even_stroke(points + points[:1], 3.2), INK + 16, corners=(0, len(points)))


def draw_flower() -> Layer:
    """The flower."""
    flower = Layer()
    outlines = [curve(petal, closed=True) for petal in PETALS]
    for outline in outlines:        # one dark edge around all of it
        flower.line(closed_stroke(outline, 7.5, every=6), INK + 6)
    for outline in outlines:
        inside = mask_of(outline)
        flower.area(outline, PETAL)
        flower.area(ellipse(*FLOWER_MIDDLE, 34, 32), PETAL_SHADE, 11, inside)
        flower.line(closed_stroke(outline, 3.2, every=6), 92, 0, inside)
    flower.lines(PETAL_FOLDS, 158, 0.3)
    for x, y, radius in STAMENS:
        flower.area(ellipse(x, y, radius, radius), 70, 0.3)
        flower.area(ellipse(x - 0.8, y - 0.9, radius * 0.5, radius * 0.5), 168, 0.3)
    return flower
