# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The soldier's head without what moves, and his nose, which lies over the stubble."""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, even_stroke, joined
from ..uniformed_mouth import INK
from .tones import EAR, SKIN, SKIN_SOFT

# the left side of his face, as a brush line
SIDE = [
    (328, 380, 5), (328.5, 430, 5), (327, 473, 5.5), (322, 491, 6), (317, 508, 6.3), (314.5, 528, 6.5), (316, 546, 6.5),
    (320.5, 565, 6.3), (326.5, 583, 6.2), (333, 602, 6.2), (338.5, 622, 6.2), (343.5, 642, 6.2), (346, 655, 6.2),
]
SKIN_REST = [(480, 665), (694, 640), (690, 500), (686, 440), (686, 330), (328, 330)]
HAIR_LEFT = [
    (316, 340), (329.5, 340), (330, 400), (330, 440), (328, 470), (324, 490), (320, 478), (317, 450), (316, 400),
]
HAIR_RIGHT = [
    (684.5, 380), (760, 420), (752, 500), (734, 492), (723, 474), (713, 466), (706, 474), (699, 488), (693, 508),
    (689.5, 496), (686.5, 477), (684.5, 455),
]
EAR_LINE = [
    (690, 502), (694, 494), (701, 482), (710, 471.5), (719, 471), (727, 480), (733, 500), (735, 530), (734, 560),
    (729, 579), (722, 593), (714, 602.5), (705, 608.5), (694, 606.5),
]
INNER_EAR = [
    [(724, 488, 2), (716, 499, 5.5), (710, 511, 6.5), (707, 522, 3)],
    [
        (709, 510, 2), (717, 517, 5.5), (722, 528, 7), (721.5, 538, 7), (715.5, 549, 6.5), (707, 562, 6), (703, 573, 6),
        (705.5, 580.5, 6), (711, 580, 5), (716, 573.5, 2),
    ],
]
# where the light on his face ends: his temple, under the brows, beside his nose
TEMPLE = [
    (628, 482), (631, 491), (638, 503), (633, 520), (626, 538), (619, 557), (614, 576), (640, 578), (658, 562),
    (671, 545), (684, 530), (690, 490), (690, 420), (650, 420), (634, 450),
]
HELMET_SHADOW = [
    (300, 330), (700, 330), (700, 446), (640, 424), (600, 411), (560, 404), (500, 396), (420, 389), (340, 387),
    (300, 388),
]
LINES_BESIDE_EYE = [
    [(640, 485, 1.5), (650, 487.5, 3.5), (662, 492, 1.5)],
    [(645, 475.5, 1.5), (653, 473.5, 3), (661, 476, 1.5)],
]
CHEEK_LEFT = [
    (333.5, 556.5, 2), (339, 564, 5), (347, 570.5, 6), (357, 573, 6), (369, 569.5, 5.5), (382, 562, 4.5),
    (396, 553.5, 1.5),
]
CHEEK_RIGHT = [
    (543, 551.5, 1.5), (559, 561.5, 4), (577, 570.5, 6), (595, 577.5, 7.5), (613, 580.5, 8.5), (630, 578.5, 8),
    (645, 571, 6.5), (659, 558.5, 5), (671, 544, 2),
]

NOSE = [
    (441.5, 477, 2), (442, 487, 5), (440.5, 497, 6), (434, 508.5, 6.5), (428.5, 521, 6.5), (430, 545, 6.5),
    (433, 570, 6.5), (436, 591, 7), (445, 603, 7), (459, 610, 7), (472, 603, 6.5), (487, 592.5, 6.5), (503, 587, 6.5),
    (518, 586, 6.5), (525, 580, 6.5), (525.5, 572, 5.5), (521, 562.5, 2),
]
NOSE_TOP = [(505, 545), (492, 505), (474, 484)]
NOSTRIL = [(419.5, 557, 2), (415, 564, 5), (414.5, 571.5, 5.5), (421, 579, 5), (431.5, 585, 4)]
NOSTRIL_REST = [(436, 588), (432, 560), (426, 552)]
BRIDGE = [(473.5, 499, 2), (479, 511, 5), (485.5, 523, 7), (482.5, 540, 6.5), (476, 557, 5), (470.5, 576, 1.5)]
NOSE_SHADE = [
    (485, 518), (491, 527), (495, 541), (496, 560), (495.5, 586), (484, 592), (466, 600), (469, 580), (476, 557),
    (483, 540),
]


class Head(NamedTuple):
    """His head, and a mask of the skin on it."""

    layer: Layer
    skin: np.ndarray


def draw_head() -> Head:
    """Ear, skin, hair and cheeks."""
    head = Layer()
    _paint_ear(head)
    outline = joined(curve(SIDE), SKIN_REST)
    skin = mask_of(outline)
    head.area(outline, SKIN)
    head.area(curve(TEMPLE, closed=True), SKIN_SOFT, 0.7, skin)
    head.area(HELMET_SHADOW, SKIN_SOFT - 14, 2.5, skin)
    head.lines(LINES_BESIDE_EYE, SKIN_SOFT - 46, 0.4)
    head.area(HAIR_RIGHT, INK)
    head.area(HAIR_LEFT, INK)
    head.lines((SIDE, CHEEK_LEFT, CHEEK_RIGHT))
    return Head(head, skin)


def _paint_ear(head: Layer) -> None:
    """The one ear that is seen."""
    outline = curve(EAR_LINE)
    head.area(outline, EAR)
    head.area(ellipse(716, 548, 13, 42, 6), EAR - 24, 5, mask_of(outline))
    head.line(even_stroke(EAR_LINE, 6, ends=(0.5, 1)))
    head.lines(INNER_EAR)


def draw_nose() -> Layer:
    """His nose with one nostril."""
    nose = Layer()
    inside = mask_of(joined(curve(NOSE), NOSE_TOP))
    nose.fill(inside, SKIN)
    nose.fill(mask_of(joined(curve(NOSTRIL), NOSTRIL_REST)), SKIN)
    nose.area(curve(NOSE_SHADE, closed=True), SKIN_SOFT, 0.7, inside)
    nose.area(ellipse(450, 588, 9, 11, 10), 246, 4, inside)
    return nose.lines((BRIDGE, NOSTRIL, NOSE))
