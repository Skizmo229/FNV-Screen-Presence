# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The police robot's head without what moves, and his nose, which lies over his mouth."""
from __future__ import annotations

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, even_stroke, joined, smooth_outline
from ..uniformed_mouth import INK
from .tones import SIDEBURN, SKIN, SKIN_SHADOW, SKIN_SOFT

EAR_LEFT = [
    (303, 452), (291, 447), (282, 446), (273, 450), (265, 458.5), (259, 470), (256, 484), (255.5, 500), (258, 515),
    (263.5, 530), (272, 543), (280, 550.5), (288, 553), (296, 550),
]
EAR_RIGHT = [
    (707, 452), (717, 447), (725, 446), (734, 450), (743, 459.5), (749.5, 472), (752.5, 487), (752, 504), (748, 521),
    (741, 537), (732, 548), (723, 553), (714, 550),
]
INNER_EAR_LEFT = [
    [(269, 477, 1.5), (273, 468, 4), (281.5, 461.5, 5), (287.5, 466, 5), (292.5, 477, 4.5), (297.5, 487, 2)],
    [
        (293, 483, 3), (286, 491, 5), (282, 500, 5), (283.5, 509, 5), (288.5, 517, 5), (291.5, 525, 5), (289, 532, 5),
        (283, 534.5, 4), (278, 530, 2),
    ],
]
INNER_EAR_RIGHT = [
    [(737, 474, 1.5), (732, 466.5, 4), (725, 461.5, 5), (720, 468, 5), (716.5, 479, 4.5), (713.5, 487, 2)],
    [
        (717, 484, 3), (724, 492, 5), (727, 500.5, 5), (724.5, 510, 5), (719, 518, 5), (717.5, 526, 5), (721, 532.5, 5),
        (726.5, 534.5, 4), (731, 530.5, 2),
    ],
]
SIDEBURN_LEFT = [(305, 440), (303, 492), (299, 532), (310, 533), (314, 516), (318, 497), (324, 478), (330, 440)]
SIDEBURN_RIGHT = [(705, 440), (707, 492), (711, 532), (700, 533), (695.5, 516), (691, 498), (684, 481), (680, 440)]
# the sides of his head, as brush lines
SIDE_LEFT = [
    (305, 446, 4), (304.5, 468, 4.5), (303, 492, 5), (300.5, 517, 5.5), (297.5, 540, 6), (295, 562, 6.5),
    (293.2, 585, 6.5), (292.5, 612, 6.5), (292.2, 640, 6.5),
]
SIDE_RIGHT = [
    (705, 446, 4), (705.5, 468, 4.5), (707, 492, 5), (709.5, 517, 5.5), (712.5, 540, 6), (715, 562, 6.5),
    (717, 585, 6.5), (718, 612, 6.5), (718.3, 640, 6.5),
]
HEAD_BOTTOM = [(292.2, 640), (296, 660), (310, 688), (400, 706), (610, 706), (700, 688), (714, 660), (718.3, 640)]
HEAD_TOP = [(705, 446), (690, 420), (505, 400), (320, 420), (305, 446)]
# the edge of the shadow under his visor, across his face
SHADOW_EDGE = [
    (300, 519), (318, 518), (331, 522), (343, 530), (356, 542), (370, 554.5), (384, 562.5), (400, 567), (420, 568),
    (438, 565), (447, 560), (458, 556.5), (466, 549), (476, 544.5), (490, 543), (505, 542.5), (520, 543), (533, 544.5),
    (543, 549), (551, 557), (562, 560), (572, 565), (590, 568), (608, 566.5), (625, 562), (641, 553), (656, 538.5),
    (671, 527), (688, 519.5), (712, 518),
]
BAG_LEFT = [(402, 548.5, 1.5), (410, 553.5, 5), (420, 554.5, 5), (430, 552, 3.5), (437, 548.5, 1.5)]
BAG_RIGHT = [(573, 549.5, 1.5), (580, 553.5, 3.5), (590, 555, 5), (600, 553.5, 5), (607.5, 548, 1.5)]

NOSE = [
    (439, 564, 2.5), (432, 571, 5), (427, 581, 6.5), (426.5, 591, 6.5), (431, 600, 6), (441, 606.5, 5.5),
    (459, 613.5, 5.5), (479, 620.5, 5.5), (492, 627, 5.5), (503, 631.5, 6), (514, 630.5, 5.5), (527, 624, 5.5),
    (543, 617.5, 5.5), (561, 611, 5.5), (576, 605, 6), (583.5, 596, 6.5), (584.5, 586, 6.5), (581, 575.5, 5),
    (573, 563, 2.5),
]
NOSE_TOP = [(573, 563), (551, 556), (533, 544.5), (505, 542.5), (476, 544.5), (458, 556), (439, 564)]
BRIDGE_LEFT = [
    (482, 524, 1.5), (474.5, 537, 4.5), (464.5, 550, 6), (458.5, 565, 6), (458, 580, 5.5), (461.5, 593, 4.5),
    (467, 606, 1.5),
]
BRIDGE_RIGHT = [
    (527, 524, 1.5), (535, 537, 4.5), (545, 550, 6), (550.5, 565, 6), (551, 580, 5.5), (548, 594, 4.5),
    (543.5, 606, 1.5),
]
FOLD_LEFT = [(408, 592, 2), (397, 600, 5), (387, 611, 6), (378.5, 625, 6), (371.5, 641, 5), (366, 660, 2)]
FOLD_RIGHT = [(602.5, 592, 2), (614.5, 602, 5), (627, 616.5, 6), (636, 632, 6), (641.5, 647, 5), (645, 661, 2)]
FOLD_SHADE_LEFT = [
    (404, 593), (388, 592.5), (374, 598), (364, 611), (360.5, 628), (361.5, 645), (366, 654), (374, 634), (386, 612),
]
FOLD_SHADE_RIGHT = [
    (607, 593), (622, 592.5), (636, 599), (646, 612), (650, 630), (648.5, 646), (645, 654), (637, 634), (624, 613),
]


def draw_head() -> Layer:
    """Ears, skin, sideburns and the shadow under his visor."""
    head = Layer()
    _paint_ear(head, EAR_LEFT, INNER_EAR_LEFT, 14)
    _paint_ear(head, EAR_RIGHT, INNER_EAR_RIGHT, -14)
    skin = smooth_outline(SIDE_LEFT, HEAD_BOTTOM, SIDE_RIGHT[::-1], HEAD_TOP)
    inside = mask_of(skin)
    head.area(skin, SKIN)
    head.area(joined(curve(SHADOW_EDGE), [(712, 400), (300, 400)]), SKIN_SHADOW, 0.6, inside)
    for sideburn in (SIDEBURN_LEFT, SIDEBURN_RIGHT):
        head.area(sideburn, SIDEBURN, 0.5, inside)
    return head.lines((BAG_LEFT, BAG_RIGHT, SIDE_LEFT, SIDE_RIGHT))


def _paint_ear(head: Layer, line: list, inner: list, inward: float) -> None:
    """An ear with its shadow, which is so far from its middle towards his face."""
    outline = curve(line)
    head.area(outline, SKIN)
    x = np.mean([point[0] for point in line])
    head.area(ellipse(x + inward, 505, 13, 40), SKIN_SOFT, 5, mask_of(outline))
    head.lines(inner, INK + 12)
    head.line(even_stroke(line, 6, ends=(0.6, 0.6)), INK)


def draw_nose() -> Layer:
    """His nose, and the folds from there to the corners of his mouth."""
    nose = Layer()
    for fold, shade in ((FOLD_LEFT, FOLD_SHADE_LEFT), (FOLD_RIGHT, FOLD_SHADE_RIGHT)):
        nose.area(curve(shade, closed=True), SKIN_SOFT, 0.8)
        nose.line(fold)
    inside = mask_of(smooth_outline(NOSE, NOSE_TOP))
    nose.fill(inside, SKIN)
    nose.area(ellipse(530, 600, 24, 26), SKIN_SOFT + 12, 7, inside)
    nose.area(ellipse(493, 566, 11, 8, -20), 246, 4, inside)
    return nose.lines((BRIDGE_LEFT, BRIDGE_RIGHT, NOSE))
