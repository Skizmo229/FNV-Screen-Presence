# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Marilyn's face without eyes, brows and mouth, and the outline that lies over it."""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, smooth_outline
from .hair import EDGE_LEFT, EDGE_RIGHT, draw_edge, thinner
from .sides import AXIS_X, on_left, on_right
from .tones import INK, SKIN, SKIN_SHADE

# her cheek and her jaw, from her hair to the middle of her chin
CHEEK = [
    (379, 358), (371, 371), (366, 385), (363.3, 400), (361.7, 420), (360.8, 445), (360.6, 480), (360.7, 510),
    (361.7, 535), (364.3, 555), (368, 573), (373, 592), (379.5, 612), (388, 631), (399, 647.5), (413, 660.5),
    (428, 671.5), (442, 681), (456, 690), (471, 698.5), (486, 705.5), (499, 710), (511, 711.5),
]
FOREHEAD_LEFT = [
    (379, 358), (400, 349), (420, 346), (440, 347), (460, 350), (480, 355), (499, 361.5), (517, 369.5),
]
FOREHEAD_RIGHT = [(517, 369.5), (530, 364.5), (545, 359), (560, 355), (575, 352), (600, 346), (643, 358)]

SIDE_SHADE = [
    (379, 358), (405, 350), (397, 365), (391, 381), (387, 400), (385, 420), (384, 441), (381, 462), (378, 482),
    (376.3, 500), (377, 520), (380.5, 540), (386, 559), (392.5, 575), (395.5, 586), (393.5, 596), (397, 608),
    (403.5, 622), (411.5, 637), (421, 651), (432, 666), (440, 680), (399, 650), (373, 594), (361, 535), (360, 440),
    (366, 385),
]
SHADOW_OF_CURL = [
    (579, 351), (577, 370), (578, 387), (581, 402), (585, 415), (592, 428), (640, 450), (662, 450), (662, 352), (600, 346),
]
# around her eyes, and down the side of her nose
LEFT_SOCKET = [
    (383, 443), (391, 430), (410, 427.5), (432, 433), (455, 443), (475, 454), (485.5, 463), (490.5, 478), (491.8, 500),
    (491.2, 520), (489, 533), (485.5, 540), (481.5, 533), (479, 520), (479.5, 503), (480, 488), (470, 479), (455, 470),
    (430, 464), (400, 465), (378, 474), (376, 452),
]
RIGHT_SOCKET = [
    (639, 443), (631, 430), (612, 427.5), (590, 433), (567, 443), (549, 454), (538.5, 463), (533.5, 476), (533.5, 486),
    (537.5, 493), (542, 487.5), (552, 479), (567, 470), (592, 464), (622, 465), (644, 474), (646, 452),
]
NOSTRIL = [(485, 560, 1), (491, 561.8, 5), (497.5, 565, 5.5), (503.5, 569.5, 1.5)]
NOSE_SHADE = [
    (484, 562), (490, 571), (500, 578), (511, 580.5), (522, 578), (532, 571), (538, 562), (531, 567), (521, 571.5),
    (511, 573), (501, 571.5), (491, 567),
]
NOSE_SHINE = ellipse(510.5, 551, 5.2, 5.8)
BEAUTY_MARK = ellipse(573.5, 580, 3.5, 3.5)
SHADE_UNDER_LIP = ellipse(AXIS_X, 655, 21, 4)


class Skin(NamedTuple):
    """Her face, and a mask of it."""

    layer: Layer
    mask: np.ndarray


def draw_skin() -> Skin:
    """Her face with its shadows, her nose and her beauty mark."""
    outline = smooth_outline(FOREHEAD_LEFT, FOREHEAD_RIGHT, on_right(CHEEK)[2:], CHEEK[::-1])
    inside = mask_of(outline)
    face = Layer().area(outline, SKIN)
    for place in (on_left, on_right):
        shade = place(SIDE_SHADE)
        face.area(smooth_outline(shade[:2], shade[1:22], shade[21:]), SKIN_SHADE, 0.6, inside)
    face.area(smooth_outline(SHADOW_OF_CURL[:6], SHADOW_OF_CURL[5:]), SKIN_SHADE, 0.6, inside)
    face.area(smooth_outline(LEFT_SOCKET[:12], LEFT_SOCKET[11:]), SKIN_SHADE, 0.7, inside)
    face.area(smooth_outline(RIGHT_SOCKET[:10], RIGHT_SOCKET[9:]), SKIN_SHADE, 0.7, inside)
    face.area(curve(NOSE_SHADE, closed=True, corners=(0, 6)), SKIN_SHADE, 0.8, inside)
    face.lines((NOSTRIL, on_right(NOSTRIL)), INK + 26, 0.2)
    face.area(NOSE_SHINE, 252, 1.2)
    face.area(BEAUTY_MARK, INK + 16, 0.3)
    face.area(SHADE_UNDER_LIP, SKIN_SHADE + 14, 2.2, inside)
    return Skin(face, inside)


def draw_front(hair: Layer, skin: np.ndarray) -> Layer:
    """What lies over her face: its outline, and the edge of her hair. skin: the mask of her face."""
    front = draw_edge(hair, skin)
    share = np.linspace(0, 1, len(CHEEK))
    for place in (on_left, on_right):
        front.line(np.column_stack([place(CHEEK), np.interp(share, [0, 0.12, 0.6, 1], [3.4, 6.2, 7, 7])]), INK)
    return front.lines((thinner(EDGE_LEFT), thinner(EDGE_RIGHT)), INK)
