# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The soldier's helmet: a dome with a net, a band around it, and a brim that is seen from below on the left.

What is seen of its inside is a part by itself, because it lies behind his head.
"""
from __future__ import annotations

import numpy as np

from ..layer import BLACK, Layer, mask_of
from ..shapes import curve, ellipse, even_stroke, joined
from .tones import HELMET, HELMET_BAND, HELMET_LINING, NET, UNDER_BRIM

DOME = [
    (281, 334), (285, 311), (290, 294), (297, 275), (306, 256), (315, 238), (325, 220), (340, 202), (354, 187),
    (371, 174), (390, 162.5), (409, 153), (431, 143.5), (454, 136.5), (484, 131.5), (509, 130), (533, 130),
    (560, 131.5), (581, 134), (602, 138.5), (625, 146.5), (647, 155.5), (669, 167), (694, 184), (716, 204), (734, 224),
    (749.5, 245), (762.5, 272), (772, 301), (778, 330), (781.5, 360), (783, 391), (782, 421), (780.5, 452),
    (779.5, 478), (780, 499),
]
# the upper edge of the band around it, from the left end of the brim to the right end, and round that
BAND_UPPER = [
    (230, 386), (233, 376), (245, 361), (261, 349), (275, 340), (293, 332), (315, 325.5), (340, 320), (365, 317.5),
    (390, 317), (415, 317.5), (440, 319), (465, 322), (490, 326), (520, 332), (550, 341.5), (575, 351.5), (597, 361.5),
    (619, 374.5), (638, 388), (656, 403.5), (678, 423.5), (700, 437), (719, 448), (738, 460), (756, 474), (772, 489),
    (782, 504), (788, 520), (787, 534), (779, 545), (764, 552.5),
]
BAND_LOWER = [
    (238, 378), (249, 368.5), (268, 360), (293, 354.5), (318, 351), (349, 349.5), (384, 349.5), (418, 351), (446, 353),
    (471, 356.5), (496, 360.5), (522, 366.5), (550, 375), (573, 383), (593, 393), (612, 407), (631, 416.5), (650, 425),
    (669, 435), (686, 446), (706, 459), (722, 471), (738, 485), (754, 501), (766, 515.5), (773, 526), (777, 536),
]
BRIM = [
    (230, 387), (230.5, 394), (236, 400), (246, 398), (257, 391), (269, 386.5), (293, 383), (318, 381), (349, 380.5),
    (384, 381), (418, 382.5), (446, 385), (471, 387.5), (496, 390), (522, 393), (548, 397), (572, 401.5), (594, 406),
    (614, 410),
]
BRIM_FOLD = [
    (456, 366, 1.5), (480, 368.5, 3), (508, 373, 4), (536, 378.5, 5), (562, 385.5, 6.5), (586, 395, 7), (606, 406, 5),
]
RIM_END = [(706, 461), (717, 470), (730, 482), (744, 500), (755, 516), (761, 530), (763, 543), (763, 554)]
SEAMS = [
    [(327, 324, 5), (318, 336, 5.5), (309, 351, 5)],
    [(369, 318, 5), (359, 332, 5.5), (348, 349, 5)],
    [(671, 418, 4.5), (679, 430, 5), (687, 445, 4.5)],
]
# the cords of the net that run up to the right, and the ones that cross them
NET_RISING = [
    [(298, 288), (331, 250.5), (374, 205), (421, 171), (452, 150.5), (478, 137)],
    [(323, 321), (349, 293), (398, 249), (451, 202), (490, 169), (508, 157), (533, 134)],
    [(400, 316), (426, 291.5), (481, 243.5), (519, 208), (544, 182.5), (567, 148), (574, 134)],
    [(484, 324), (521, 284.5), (553, 252), (584, 214), (608, 175.5), (621, 147)],
    [(550, 340), (570, 323), (603, 286), (626, 257.5), (644, 232), (653.5, 206), (659, 163)],
    [(608, 367), (640, 342), (659, 322), (684, 292), (696.5, 263), (708, 238), (713, 203)],
    [(655, 402), (681, 385), (706, 361), (723, 339), (744, 307), (756, 284), (766, 268)],
    [(700, 435), (728, 413), (745, 395), (761, 374), (780, 346)],
    [(741, 459), (760, 437), (781, 405)],
]
NET_FALLING = [
    [(293, 292), (296, 302), (302, 329)],
    [(323, 226), (331, 250.5), (347, 293.5), (358, 318)],
    [(366, 178), (375, 204.5), (398, 248.5), (426, 292), (452, 320)],
    [(420, 149), (431, 172.5), (451, 203), (481, 243.5), (521, 283.5), (570, 323), (604, 364)],
    [
        (478, 133), (507, 157), (544, 182.5), (584, 215), (626, 258), (645, 289), (659, 322), (673, 360), (681, 387),
        (687, 426),
    ],
    [
        (556, 133), (572, 149), (609, 175.5), (637, 191), (654, 209), (678, 236), (696, 263), (712, 300.5), (723, 340),
        (730, 382), (734, 421), (734, 457),
    ],
    [(681, 177), (706, 204), (731, 241), (747, 283), (755.5, 317), (761, 372), (762, 400), (760.5, 437), (757, 474)],
]
NET_ON_BRIM = [
    [(283, 358), (273, 383)],
    [(354, 351), (337, 381)],
    [(372, 351), (392, 381)],
    [(441, 354), (414, 382)],
    [(492, 371), (482, 389)],
]
# parts of the band's edges, as positions in their lists
UNDER_DOME = slice(4, 27)
OVER_BRIM = slice(None, 16)
BAND_FRONT = slice(None, 21)
BAND_END = slice(20, None)
CORD_WIDTH, CORD_WIDTH_ON_BRIM = 4.6, 4.4

# the inside: the dark lining, and the rim that is seen from below
LINING = [
    (240, 408), (250, 428), (262, 446), (275, 462), (288, 478), (303, 492), (317, 505), (345, 505), (345, 370),
    (300, 384), (270, 402),
]
LINING_EDGE = [
    (236, 403, 5), (243, 418, 6), (253, 433.5, 6), (263, 447, 6), (275, 462.5, 6), (288, 478, 6), (303, 492, 6),
    (318, 505, 6),
]
RIM_LOWER = [
    (231, 396, 5), (238, 407, 5.5), (249, 413, 5.5), (266, 410.5, 5.5), (287, 402.5, 5.5), (306, 392, 5.5),
    (320, 383, 5),
]


def draw_helmet() -> Layer:
    """The helmet, sitting straight."""
    helmet = Layer()
    _paint_dome(helmet)
    _paint_brim(helmet)
    _paint_band(helmet)
    _paint_edges(helmet)
    return helmet


def _paint_dome(helmet: Layer) -> None:
    """The dome with its light, its shade and the net."""
    outline = joined(curve(DOME), curve(BAND_UPPER[UNDER_DOME])[::-1])
    inside = mask_of(outline)
    helmet.area(outline, HELMET)
    helmet.area(ellipse(445, 225, 95, 60, -32), HELMET + 12, 26, inside)
    helmet.area(ellipse(752, 400, 34, 130, -4), HELMET - 18, 16, inside)
    for cord in NET_RISING + NET_FALLING:
        helmet.line(even_stroke(cord, CORD_WIDTH), NET, 0.35, inside)


def _paint_brim(helmet: Layer) -> None:
    """The brim on the left, seen from below."""
    outline = joined(curve(BAND_LOWER[OVER_BRIM]), curve(BRIM)[::-1])
    inside = mask_of(outline)
    helmet.area(outline, UNDER_BRIM)
    for start, end in NET_ON_BRIM:
        middle = np.mean((start, end), 0)
        helmet.line(even_stroke([start, middle, end], CORD_WIDTH_ON_BRIM), NET, 0.35, inside)


def _paint_band(helmet: Layer) -> None:
    """The band around the helmet, and its darker end on the right."""
    outline = joined(curve(BAND_UPPER), curve(RIM_END)[::-1], curve(BAND_LOWER[BAND_FRONT])[::-1])
    helmet.area(outline, HELMET_BAND)
    end = joined(curve(BAND_LOWER[BAND_END]), [(764, 556)], curve(RIM_END)[::-1])
    helmet.area(end, HELMET_BAND - 26, 0.5, mask_of(outline))


def _paint_edges(helmet: Layer) -> None:
    """All ink lines of the helmet."""
    helmet.lines(SEAMS)
    helmet.line(BRIM_FOLD)
    helmet.line(even_stroke(BRIM, 6.5, ends=(0.9, 0.6)))
    helmet.line(even_stroke(BAND_LOWER, 5.5, ends=(0.4, 0.35)))
    around_end = BAND_UPPER + RIM_END[-2::-1]
    helmet.line(even_stroke(around_end, 6, ends=(1, 0.3)), corners=(len(BAND_UPPER) - 1,))
    helmet.area(ellipse(*BAND_UPPER[-1], 3.2, 3.2), BLACK)      # closes that corner
    last = len(DOME) - 1
    widths = np.interp(np.arange(len(DOME)), [0, 14, 24, last], [6, 6, 8, 7.5])
    helmet.line(np.column_stack([DOME, widths]))


def draw_helmet_inside() -> Layer:
    """The lining and the lower rim, behind his head."""
    inside = Layer().area(LINING, HELMET_LINING)
    inside.area(joined(curve(RIM_LOWER), [(330, 370), (240, 370), (229, 390)]), HELMET_BAND - 6)
    return inside.lines((LINING_EDGE, RIM_LOWER))
