# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Marilyn's hair: what is behind her face, its two ends that flip outwards, and its edge over her forehead."""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ..drawn_face import Point
from ..layer import Layer, mask_of
from ..shapes import curve, joined, smooth_outline
from .sides import PLACINGS, Placing, on_left, on_right
from .tones import HAIR, HAIR_SHADE, HAIR_SHINE, INK

LINE = 6.3                  # the width of her outlines
THINNER = 0.84              # the widths in the lists below were measured in the game's blurred picture
TAPER = 14                  # points at each end of an outline in which its width changes

# her outline, from where the left end begins to flip, over the top, to the tip of the curl
OUTLINE = [
    (311, 567.3), (306.5, 560), (294, 540), (281.5, 520), (270, 500), (261, 480), (255.5, 460), (253.5, 440), (255, 420),
    (259, 400), (265.5, 380), (274.5, 360), (285.5, 340), (298, 320), (313, 300), (329.5, 280), (347.5, 260),
    (368.5, 240), (393, 222), (420, 208.5), (450, 199.5), (480, 195), (510, 193.8), (540, 195), (563, 197.5), (583, 202),
    (602, 209.5), (622, 221), (642, 236),
]
OUTLINE_OF_CURL = [(661, 252.5), (680, 271), (700, 292), (712, 306), (723, 320)]
TOP = curve(OUTLINE + OUTLINE_OF_CURL)
BEHIND_CURL = [(622, 221), (640, 240), (660, 262), (682, 284), (704, 306), (718, 326), (728, 338)]
BELOW_EARS = [(699, 566), (676, 572), (640, 574), (382, 574), (346, 572), (323, 566)]

# the left end: the inside of the flip, its two tips, and the third one below
FLIP_INSIDE = [
    (294, 540), (300.5, 550), (306.5, 560), (315, 574), (319, 589), (318, 602), (311.5, 613), (302.5, 621), (294, 624),
    (286, 622), (279, 616), (275, 606), (276, 596),
]
FLIP_TIP = [(276, 596), (268, 601.5), (262.5, 610), (259.8, 620), (260, 630), (262.5, 638), (267, 645.5)]
FLIP_NOTCH = [(267, 645.5), (258, 642), (250, 634)]
FLIP_OUTSIDE = [
    (250, 634), (246, 645), (244.5, 658), (246, 672), (250, 687), (257, 701), (268, 716), (282, 729), (300, 739),
    (320, 744), (340, 745.5), (360, 743.5), (374, 740), (384, 735.5),
]
FLIP_LOW_NOTCH = [(384, 735.5), (377, 746.5), (369.5, 757)]
FLIP_LOW_TIP = [
    (369.5, 757), (386, 757.5), (402, 755), (418, 750.5), (432, 742), (443, 730), (449, 716), (451.5, 702), (450.5, 684),
]
FLIP_INNER_EDGE = [(452, 640), (420, 590), (385, 545), (340, 540)]      # behind the rest of her hair
FLIP_HOOK = (342, 566)      # it swings around this point
# what is light in it: the strand that rolls outwards, a second one below, and a sliver at the third tip
ROLL = [
    (324, 520), (333, 538), (341, 562), (348.5, 585), (350, 600), (346, 618), (337, 633), (322, 645.5), (306, 651),
    (290, 651.5), (276, 649), (267, 645.5),
]
SECOND_STRAND = [
    (250, 634), (258, 642), (267, 645.5), (281, 654.5), (300, 660.5), (322, 662), (313, 671), (298, 678.5), (281, 680),
    (264, 674), (252, 663), (246, 650),
]
SLIVER = [(409, 706), (397, 721), (388.5, 737), (382, 751), (389, 751.5), (397, 741), (404, 726)]
FLIP_SHINE = [
    (311, 560), (321, 577), (325, 592), (322, 607), (312, 620), (300, 629), (290, 631), (300, 636), (316, 628), (328, 614),
    (333, 597), (328, 578), (318, 560),
]

# the shadow between her face and the outer strand, with a light lock that ends in it
INNER_SHADE = [
    (378, 359), (363, 364), (349, 377), (338, 391), (331, 406), (328.5, 424), (330.5, 440), (336, 453), (344, 475),
    (330, 466), (317, 455), (306.5, 445), (309.5, 468), (315, 488), (323, 508), (331, 526), (338, 546), (349, 588),
    (385, 610), (385, 360),
]
OUTER_SHINE = [
    (268, 400), (262, 430), (264, 462), (274, 494), (290, 524), (303, 546), (296, 516), (284, 486), (277, 456), (276, 426),
]

# the strands that are combed back from her forehead
COMBED = [
    [
        (419, 211, 4), (406, 219.5, 6), (394, 231, 7), (384.5, 244, 7.5), (377.5, 257, 7.5), (375, 268, 7.5),
        (377.5, 278, 7.5), (386, 288, 7.5), (400, 300, 7.2), (417, 312.5, 7), (435, 323.5, 6.5), (455, 334, 6),
        (475, 344, 5), (492, 352, 3.5), (506, 360, 1),
    ],
    [
        (524, 194.5, 2), (502, 200, 4.5), (480, 207.5, 6), (462, 218.5, 7), (446, 232, 7), (436, 244.5, 7.5),
        (433.5, 255, 7.5), (437, 267, 7.5), (445, 281, 7.2), (456, 297, 7), (470, 314, 6.5), (483, 329, 5.5),
        (496, 343, 4), (508, 357, 1),
    ],
    [
        (288, 338, 5), (301, 332, 7), (318, 326, 6.8), (337, 322.5, 6.5), (358, 321, 6.2), (378, 322, 5.8),
        (398, 326, 4.8), (412, 331, 3.4), (426, 338, 1),
    ],
]
# the lock that is rolled up in front of them
POMPADOUR = [
    (558, 275.5, 1), (546, 269.5, 4.5), (532, 268, 7), (518, 272.5, 7.5), (507, 281.5, 7.8), (500, 294, 8),
    (497.5, 308, 7.8), (499, 323, 7), (503.5, 337, 5), (510, 351, 1),
]
POMPADOUR_SHADE = [
    (558, 275.5), (571, 284), (581, 294), (589, 304), (587.5, 288), (585, 271), (581, 256), (574.5, 240), (572, 234.5),
    (586, 243), (596, 254), (603, 268), (607, 300), (600, 334), (596, 349), (575, 352), (545, 359), (517, 368), (508, 352),
    (499, 323), (497.5, 308), (500, 294), (507, 281.5), (518, 272.5), (532, 268), (546, 269.5),
]
POMPADOUR_SHINE = [
    (516, 354), (513, 338), (515.5, 322), (522, 309), (532, 301), (544, 297.5), (556, 297), (545, 301.5), (534, 308),
    (526, 318), (521.5, 332), (520, 348),
]
SHINES = [
    [
        (386, 251), (393, 238), (404, 226), (418, 214.5), (440, 206), (468, 200.5), (492, 199.5), (478, 208), (460, 220),
        (444, 233.5), (434, 247), (432, 254), (416, 250.5), (400, 252.5),
    ],
    [
        (437, 247), (447, 235), (463, 224), (500, 221), (545, 225), (563, 231), (545, 234.5), (515, 239), (490, 245),
        (470, 250), (451, 250),
    ],
    [
        (361, 253), (377, 238), (396, 224.5), (408, 219), (393, 232), (383, 246), (375, 258), (366, 266), (358, 266),
    ],
    [
        (300, 334), (318, 330), (340, 327.5), (362, 327.5), (344, 333), (322, 339), (306, 348), (292, 364), (289, 352),
    ],
]

# the edge of her hair over her forehead: from the end of the left strand to the point in the middle, and on to the curl
EDGE_LEFT = [
    (337, 454, 1), (331.5, 443, 4.5), (328.5, 430, 7), (328.5, 416, 8), (332, 403, 8.5), (339, 389.5, 8.8),
    (349.5, 376, 9), (363, 364, 9), (380, 355, 9), (400, 349, 8.5), (420, 346.3, 8.2), (440, 346.8, 8), (460, 350, 7.8),
    (480, 355, 7.6), (499, 361.5, 7.4), (517, 369.5, 5),
]
EDGE_RIGHT = [
    (517, 369.5, 5), (530, 364.5, 7), (545, 359, 7.4), (560, 355, 7.4), (575, 352, 7), (588, 349.5, 6), (602, 347, 4),
]
BESIDE_FACE = 7             # so many points of its left part are beside her face, and not above it
ABOVE_FOREHEAD = [(640, 300), (420, 300), (380, 330)]


class Hanging(NamedTuple):
    """A part that swings, and the point it turns around."""

    layer: Layer
    hook: Point


class Hair(NamedTuple):
    """The hair behind her face, and a mask of it."""

    layer: Layer
    mask: np.ndarray


def outline_stroke(points: np.ndarray, ends: tuple[float, float] = (1, 1)) -> np.ndarray:
    """A line of her outline. ends: how much of its width is left at its first and at its last point."""
    line = np.asarray(points, float)[:, :2]
    along = np.r_[0, np.cumsum(np.hypot(*np.diff(line, axis=0).T))]
    taper = min(TAPER, along[-1] / 3)
    places = [0, taper, along[-1] - taper, along[-1]]
    return np.column_stack([line, np.interp(along, places, [LINE * ends[0], LINE, LINE, LINE * ends[1]])])


def thinner(points: list[tuple[float, float, float]]) -> np.ndarray:
    """A line within her hair, with the widths that it is drawn with."""
    return np.array(points, float) * (1, 1, THINNER)


def draw_flips() -> tuple[Hanging, Hanging]:
    """The two ends of her hair, the left one and the right one."""
    left, right = (Hanging(_draw_flip(place), tuple(place([FLIP_HOOK])[0])) for place in PLACINGS.values())
    return left, right


def _draw_flip(place: Placing) -> Layer:
    """One end of her hair."""
    rims = (FLIP_INSIDE, FLIP_TIP, FLIP_NOTCH, FLIP_OUTSIDE, FLIP_LOW_NOTCH, FLIP_LOW_TIP)
    outline = joined(smooth_outline(*(place(rim) for rim in rims)), place(FLIP_INNER_EDGE))
    inside = mask_of(outline)
    flip = Layer().area(outline, HAIR_SHADE)
    flip.area(joined(smooth_outline(place(FLIP_INSIDE), place(FLIP_TIP)), curve(place(ROLL))[::-1]), HAIR, 0.4, inside)
    second = (SECOND_STRAND[:3], SECOND_STRAND[2:6], SECOND_STRAND[5:] + SECOND_STRAND[:1])
    flip.area(smooth_outline(*map(place, second)), HAIR, 0.4, inside)
    sliver = (SLIVER[:4], SLIVER[3:5], SLIVER[4:] + SLIVER[:1])
    flip.area(smooth_outline(*map(place, sliver)), HAIR, 0.4, inside)
    flip.area(curve(place(FLIP_SHINE), closed=True), HAIR_SHINE, 1.2, inside)
    ends = ((0.2, 0.7), (0.7, 0.8), (0.8, 0.7), (0.7, 0.8), (0.8, 0.8), (0.8, 1))
    for rim, widths in zip(rims, ends):
        flip.line(outline_stroke(place(rim), widths), INK)
    return flip


def draw_hair() -> Hair:
    """All of her hair that is behind her face, without its two ends."""
    right = on_right(OUTLINE[:15])[::-1][2:]        # comes out from behind the curl
    outline = joined(curve(OUTLINE[:-1]), curve(BEHIND_CURL), curve(right), BELOW_EARS)
    inside = mask_of(outline)
    hair = Layer().area(outline, HAIR)
    for place in (on_left, on_right):
        shade = (INNER_SHADE[:9], INNER_SHADE[8:12], INNER_SHADE[11:])
        hair.area(smooth_outline(*map(place, shade)), HAIR_SHADE, 0.5, inside)
    for shine in SHINES:
        hair.area(curve(shine, closed=True), HAIR_SHINE, 0.9, inside)
    for place in (on_left, on_right):
        hair.area(curve(place(OUTER_SHINE), closed=True), HAIR_SHINE, 1.6, inside)
    shade = (POMPADOUR_SHADE[:4], POMPADOUR_SHADE[3:9], POMPADOUR_SHADE[8:18], POMPADOUR_SHADE[17:])
    hair.area(smooth_outline(*shade), HAIR_SHADE, 0.5, inside)
    hair.area(curve(POMPADOUR_SHINE, closed=True, corners=(0, 6)), HAIR, 0.5, inside)
    without_curl = TOP[(TOP[:, 0] < 618) | (TOP[:, 1] > 400)][::8]
    hair.line(outline_stroke(without_curl, (1, 0.2)), INK)
    hair.line(outline_stroke(right), INK)
    for strand in (*COMBED, POMPADOUR):
        hair.line(thinner(strand), INK)
    return Hair(hair, inside)


def draw_edge(hair: Layer, skin: np.ndarray) -> Layer:
    """Her hair right above her forehead, so that a raised brow goes under it. skin: the mask of her face."""
    left = [point[:2] for point in EDGE_LEFT[BESIDE_FACE:]]
    right = [point[:2] for point in EDGE_RIGHT]
    outline = joined(curve(left), curve(right), ABOVE_FOREHEAD)
    return hair.only(mask_of(outline) * (1 - skin))
