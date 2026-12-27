# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Victor's neckerchief, which the plugin lets sway in a light wind, and his neck, which stays where it is behind it."""
from __future__ import annotations

from ..layer import BLACK, Layer, mask_of
from ..shapes import curve
from .outlines import Outlines
from .tones import FOLD, NECKERCHIEF, NECKERCHIEF_DARK, NECKERCHIEF_LIGHT, SKIN_DARK

SHAPE = [
    (180, 480), (365, 498), (414, 546), (416.5, 579), (426, 582.5), (440, 592), (460, 602), (480, 609.5), (500, 616),
    (520, 622), (540, 627), (560, 629.5), (574, 629.5), (582, 627), (592, 621), (600, 612), (598, 604), (602, 597),
    (625, 590), (720, 640), (720, 840), (170, 840),
]
# a bit of the line of his neck, above the neckerchief's corner, that would stay behind when he leans
BIT_OF_NECK_LINE = [(408, 530), (420, 530), (420, 560), (411.5, 553)]
UPPER_END_LIGHT = [(230, 480), (372, 500), (420, 575), (330, 590), (240, 510)]
LOWER_END_LIGHT = [(190, 650), (300, 590), (420, 604), (420, 650), (300, 665)]
FRONT_SHADE = [(400, 600), (470, 625), (560, 675), (610, 680), (630, 650), (680, 820), (400, 700)]

NECK = [(424, 540), (470, 560), (585, 580), (600, 595), (601, 640), (470, 650), (424, 610)]
NECK_LIGHT = [(563, 585), (582, 585), (582, 628), (568, 634), (562, 622)]
NECK_LIGHT_EDGE = [(563, 586, 1.5), (561.5, 612, 2), (563, 630, 1.5)]
NECK_LINE_LEFT = [(421, 545), (428, 545), (431, 620), (417.5, 620), (417.5, 577)]
NECK_LINE_RIGHT = [(581.5, 588), (599, 590), (601, 640), (581.5, 640)]
GAP_BESIDE_NECKERCHIEF = [(413, 560), (421, 557), (421, 582), (413, 582)]   # opens when he leans, so it is filled


def draw_neckerchief(outlines: Outlines) -> Layer:
    """The neckerchief with its two ends and the traced lines on it."""
    layer = Layer.filled(NECKERCHIEF)
    layer.area(UPPER_END_LIGHT, NECKERCHIEF_LIGHT, 1)
    layer.area(LOWER_END_LIGHT, NECKERCHIEF_LIGHT, 1)
    layer.area(FRONT_SHADE, NECKERCHIEF_DARK, 6)
    layer.fill(outlines.ink, BLACK)
    shape = mask_of(SHAPE) * (1 - mask_of(BIT_OF_NECK_LINE))
    return layer.shaped(outlines.figure * shape)


def draw_neck() -> Layer:
    """What is seen of his neck between head and neckerchief, and more of it for when he leans."""
    neck = Layer().area(NECK, SKIN_DARK)
    neck.area(curve(NECK_LIGHT, closed=True, corners=(0, 1)), 80, 0.6)
    neck.line(NECK_LIGHT_EDGE, FOLD, 0.5)
    for line in (NECK_LINE_LEFT, GAP_BESIDE_NECKERCHIEF, NECK_LINE_RIGHT):
        neck.area(line, BLACK)
    return neck
