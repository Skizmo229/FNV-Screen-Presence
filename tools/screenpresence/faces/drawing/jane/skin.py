# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Jane's face without eyes, brows and mouth. The shadows are where her "alert" picture shows them: under the roll of
her hair, down both cheeks, beside her nose."""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, smooth_outline
from .tones import INK, SKIN, SKIN_LINE, SKIN_SHADE

# the outline of her face, in pieces that meet
FOREHEAD = [
    (341, 456), (362, 453), (381, 447), (396, 438), (408, 425), (416, 409), (421, 392), (425, 375), (432, 354),
    (443, 334), (459, 318), (481, 308), (506, 305), (528, 308), (546, 318), (562, 330), (582, 338), (601, 348),
    (617, 362), (629, 380), (637, 401), (640, 424),
]
CHEEK_RIGHT = [
    (640, 424), (639, 448), (636, 472), (634, 500), (633, 530), (631, 555), (628, 580), (624, 603), (617, 623),
    (607, 641), (594, 658), (578, 674), (562, 687),
]
CHIN = [
    (562, 687), (546, 698.5), (528, 709), (509, 717.5), (488, 721.5), (467, 717.5), (448, 709.5), (430, 700.5),
    (413, 689.5),
]
CHEEK_LEFT = [
    (413, 689.5), (395, 674), (379, 657), (365, 638), (355, 617), (350, 594), (348, 568), (346, 540), (344.5, 510),
    (343.5, 480), (341, 456),
]
JAW_LINE = [
    (405, 686, 2), (413, 691, 5), (430, 702, 6.5), (448, 711.5, 7), (467, 719.5, 7.5), (488, 723.5, 8),
    (509, 719.5, 7.5), (528, 711, 7), (546, 700.5, 6.5), (562, 689.5, 5), (570, 684, 2),
]

SHADOW_LEFT = [
    (341, 456), (396, 438), (421, 392), (432, 354), (459, 318), (500, 304), (497, 316), (473, 333), (455, 358),
    (444, 392), (434, 421), (423, 445), (404, 441), (392, 446), (372, 456), (356, 474), (352, 500), (353.5, 524),
    (358, 548), (365, 572), (369, 598), (372, 622), (381, 645), (396, 664), (414, 684), (400, 684), (376, 658),
    (352, 616), (344, 560),
]
SHADOW_RIGHT = [
    (641, 440), (632, 462), (625, 484), (624.5, 512), (621, 540), (613, 568), (605, 594), (602, 620), (594, 643),
    (581, 663), (563, 684), (580, 678), (608, 642), (628, 604), (637, 540),
]
SHADOW_EDGES = [
    [(499, 314, 1), (473, 333, 2), (455, 358, 2.2), (444, 392, 2.2), (434, 421, 2.2), (424, 444, 1)],
    [
        (352, 500, 1), (353.5, 524, 2), (358, 548, 2.2), (365, 572, 2.2), (369, 598, 2.2), (372, 622, 2.2),
        (381, 645, 2), (396, 664, 1),
    ],
    [
        (625, 484, 1), (624.5, 512, 2), (621, 540, 2.2), (613, 568, 2.2), (605, 594, 2.2), (602, 620, 2.2),
        (594, 643, 2), (581, 663, 1),
    ],
]

NOSE_SIDE_SHADE = [
    (459, 494), (463, 505), (467, 525), (468, 545), (465.5, 560), (461.5, 553), (459, 535), (458.5, 512),
]
NOSE_SHADE = [
    (463, 592), (476, 599), (488, 604), (500, 599.5), (513, 592), (506, 601), (496, 607), (488, 609), (480, 607.5),
    (470, 601.5),
]
NOSTRILS = [
    [(462, 585.5, 2), (468, 584.5, 5), (474.5, 588, 5), (481, 594, 2)],
    [(497, 594, 2), (503, 588, 5), (509, 584.5, 5), (514.5, 586, 2)],
]
NOSE_TIP = [(481, 594.5, 1), (488, 597, 2.2), (497, 594.5, 1)]
SHADE_UNDER_LIP = ellipse(488, 668, 20, 4.5)


class Skin(NamedTuple):
    """Her face, and a mask of it."""

    layer: Layer
    mask: np.ndarray


def draw_skin() -> Skin:
    """Her face with its shadows and her nose."""
    outline = smooth_outline(FOREHEAD, CHEEK_RIGHT, CHIN, CHEEK_LEFT)
    inside = mask_of(outline)
    face = Layer().area(outline, SKIN)
    face.area(curve(SHADOW_LEFT, closed=True), SKIN_SHADE, 0.7, inside)
    face.area(curve(SHADOW_RIGHT, closed=True), SKIN_SHADE, 0.7, inside)
    face.area(curve(NOSE_SIDE_SHADE, closed=True), SKIN_SHADE, 2, inside)
    face.lines(SHADOW_EDGES, SKIN_LINE, 0.6, inside)
    face.area(curve(NOSE_SHADE, closed=True), SKIN_SHADE, 1.2, inside)
    face.lines(NOSTRILS, INK + 40, 0.3)
    face.line(NOSE_TIP, SKIN_LINE - 30, 0.4)
    face.area(SHADE_UNDER_LIP, SKIN_SHADE, 2.5, inside)
    return Skin(face, inside)
