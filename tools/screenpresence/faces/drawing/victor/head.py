# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Victor's hat, hair, ear and face, without eyes, brows, mouth and cigarette."""
from __future__ import annotations

import numpy as np

from ..layer import BLACK, Layer, mask_of
from ..shapes import curve, ellipse, joined
from .outlines import Outlines
from .tones import FOLD, HAT, SKIN_DARK, SKIN_LIGHT, SKIN_LINE

LOWER_JAW = [
    (441, 565), (450, 574), (460, 581), (470, 587), (480, 592), (490, 596), (500, 599.5), (510, 603), (520, 606),
    (530, 608), (540, 609.5), (550, 610), (560, 610), (570, 609.5), (580, 608.5), (590, 607.5),
]
# where light meets shadow on his face, from the brim down to the jaw
LIGHT_EDGE_NOSE = [
    (586, 360), (578, 371), (574, 385), (570.5, 400), (571.5, 415), (576, 430), (580, 448), (581, 465), (580, 479),
    (576, 491),
]
LIGHT_EDGE_LIP = [(561, 490), (553, 497), (546, 505), (541, 514), (539, 524), (541, 535), (549, 545)]
LIGHT_EDGE_CHIN = [(549, 545), (541, 551), (529, 558), (519, 566), (510, 576), (504, 588), (500, 601)]
LIGHT_EDGE_WIDTH = 3.2
LIGHT_SIDE = [(505, 620), (680, 620), (690, 340), (600, 340)]       # the rest of the outline of what is in the light

FACE = [
    (425, 335), (440, 312), (455, 311), (470, 320), (500, 332), (530, 344), (565, 356), (600, 366), (640, 369),
    (654, 367), (651, 390), (645, 410), (646, 440), (648.5, 462), (639, 490), (626, 518), (612, 562), (602, 606),
    (590, 616), *((x, y + 8) for x, y in LOWER_JAW[::-1]), (448, 628), (419, 628), (420, 500), (400, 494), (376, 462),
    (363, 425), (370, 402), (390, 396), (415, 420),
]
# all above the neckerchief
SHAPE = [
    (0, 0), (1024, 0), (1024, 560), (640, 560), (607, 600), (598, 610), (590, 611.8),
    *((x, y + 4.2) for x, y in LOWER_JAW[::-1]), (441, 640), (412, 640), (416.5, 579), (414, 546), (365, 498),
    (0, 480),
]
BEHIND_NECKERCHIEF = [(418, 575), (443, 575), (443, 640), (416.5, 640)]     # seen when his head lifts

HAT_SHADE = [(440, 130), (640, 150), (665, 345), (560, 290), (450, 190)]
HAT_BAND_SHEEN = [(603, 305), (639, 308), (646, 316), (648, 333), (638, 332), (618, 320)]
FADES_INTO_HAT = [(642, 392), (662, 392), (662, 442), (646.5, 442), (643, 430)]     # his face has no line here

CHEEK = [(610, 462), (620, 457), (632, 456), (650, 460), (650, 475), (640, 498), (633, 500), (620, 478)]
CHEEK_EDGE = [(610, 461, 2), (620, 457, 3), (632, 456, 3), (644, 459, 2.5)]
# the marks of the original
BAG_UNDER_LEFT_EYE = [
    (436, 438), (446, 431), (462, 428.5), (478, 429), (490, 438), (503, 440), (516, 436), (523, 428), (524, 436),
    (513, 445), (494, 448), (468, 448), (448, 446),
]
BAG_UNDER_RIGHT_EYE = [(601, 440, 2), (612, 443.5, 3), (624, 438, 2)]
TEMPLE_LINES = (
    ([(441, 407, 3), (455, 408, 2)], 52),
    ([(438, 423, 3), (450, 419, 3.5), (462, 417.5, 2)], 53),
)
SPOT_ON_NOSE = ellipse(551, 448, 7, 5, 35)
EAR_LIGHT = [(371, 440, 3), (374, 418, 5), (386, 406, 5), (400, 412, 4)]
NECK_LINE = [(420.7, 560, 8.5), (420.7, 640, 8.5)]
NECKERCHIEF_TOP_LINE = [(425.5, 572), (438, 581), (450, 586), (470, 598), (470, 640), (425.5, 640)]


def draw_head(outlines: Outlines) -> Layer:
    """His head with all that never moves on it."""
    head = Layer.filled(HAT)
    head.area(HAT_SHADE, 92, 1)
    _paint_light_and_shadow(head, mask_of(FACE))
    _paint_marks(head)
    head.line(NECK_LINE)
    # the neckerchief's upper line has to stay behind when his head lifts
    head.fill(outlines.ink * (1 - mask_of(NECKERCHIEF_TOP_LINE)), BLACK)
    head.line(_line_under_jaw())
    head.area(curve(HAT_BAND_SHEEN, closed=True), 11, 1.5)
    return head.shaped(np.maximum(outlines.figure, mask_of(BEHIND_NECKERCHIEF)) * mask_of(SHAPE))


def _paint_light_and_shadow(head: Layer, face: np.ndarray) -> None:
    """His face: dark on the left, light on the right, with a soft line where they meet."""
    head.fill(face, SKIN_DARK)
    light = joined(curve(LIGHT_EDGE_NOSE), [(566, 489)], curve(LIGHT_EDGE_LIP), curve(LIGHT_EDGE_CHIN), LIGHT_SIDE)
    head.area(light, SKIN_LIGHT, 0.4, face)
    for edge in (LIGHT_EDGE_NOSE, LIGHT_EDGE_LIP + LIGHT_EDGE_CHIN[1:]):
        head.line([(x, y, LIGHT_EDGE_WIDTH) for x, y in edge], SKIN_LINE, 0.8, face)
    head.area(FADES_INTO_HAT, 92, 3.5)
    head.area(curve(CHEEK, closed=True, corners=(0, 3, 5)), SKIN_DARK, 0.6, face)
    head.line(CHEEK_EDGE, SKIN_LINE, 0.8, face)


def _paint_marks(head: Layer) -> None:
    """The small marks of the original: bags, temple, nose, ear."""
    head.area(curve(BAG_UNDER_LEFT_EYE, closed=True), FOLD, 1.6)
    head.line(BAG_UNDER_RIGHT_EYE, 60, 0.8)
    for line, tone in TEMPLE_LINES:
        head.line(line, tone, 1.5)
    head.area(SPOT_ON_NOSE, 53, 1.8)
    head.line(EAR_LIGHT, 73, 1.5, strength=0.8)


def _line_under_jaw() -> list[tuple[float, float, float]]:
    """The line of his jaw as far as the edge of this part, or a light rim would show in front of the neckerchief."""
    return [(x, y + 1.9, float(np.interp(x, [470, 490], [1.2, 4.8]))) for x, y in LOWER_JAW if x >= 470]
