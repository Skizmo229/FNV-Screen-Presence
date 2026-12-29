# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The big curl over Marilyn's right eye. It lies in front of everything else, and swings a little."""
from __future__ import annotations

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import curve, joined, smooth_outline
from .hair import TOP, Hanging, outline_stroke, thinner
from .tones import HAIR, HAIR_SHADE, HAIR_SHINE, INK

INSIDE = [
    (548, 229.5), (560, 231), (573, 235), (586, 243), (596, 254), (603, 268), (606.5, 284), (607, 300), (604.5, 317),
    (600, 334), (596, 350), (594, 366), (595.5, 383), (600, 399), (608.5, 413.5), (620, 427), (634, 437), (650, 443.5),
    (668, 446), (685, 445), (700, 440), (712, 433), (721.5, 424), (727, 415),
]
NOTCH = [(727, 415), (716, 415.5), (705, 414)]
OUTSIDE = [
    (705, 414), (714, 406.5), (724, 396), (732, 383), (738, 370), (741.5, 355), (742, 340), (740, 326), (736.5, 316),
]
TIP = [(736.5, 316), (730, 321.5), (723, 320)]
LOCK = [
    (683, 306, 1), (690, 316, 5.5), (699, 324, 7), (710, 329.5, 7.5), (721, 329, 7.5), (731, 324, 6), (737, 317, 2),
]
SHADE = [
    (650, 383), (658, 392.5), (669, 398), (684, 400), (700, 397.5), (713, 391), (724, 381), (727, 384), (718, 397),
    (706, 409), (690, 415), (674, 411.5), (660, 401.5),
]
SHINE = [
    (566, 230.5), (582, 223), (604, 224), (622, 234), (619, 249), (613.5, 265), (610.5, 286), (606.5, 268), (598.5, 252),
    (586, 240),
]
SHINE_OF_TIP = [
    (700, 300), (712, 316), (722, 322), (736, 326), (737, 345), (733, 362), (726, 352), (716, 338), (704, 322), (694, 306),
]
HOOK = (598, 238)           # it swings around this point
BEGINS_X, FREE_FROM_X = 590, 607    # of the line on top of her head: where the curl's own line begins, and its area


def draw_curl() -> tuple[Hanging, np.ndarray]:
    """The curl, and a mask of it."""
    top = TOP[TOP[:, 0] >= BEGINS_X]
    outline = joined(smooth_outline(INSIDE, NOTCH, OUTSIDE, TIP), top[top[:, 0] >= FREE_FROM_X][::-1])
    inside = mask_of(outline)
    curl = Layer().area(outline, HAIR)
    curl.area(smooth_outline(SHADE[:7], SHADE[6:] + SHADE[:1]), HAIR_SHADE, 0.6, inside)
    curl.area(curve(SHINE, closed=True), HAIR_SHINE, 1, inside)
    curl.area(curve(SHINE_OF_TIP, closed=True), HAIR_SHINE, 1.5, inside)
    # it begins inside the line on top of her head
    curl.line(outline_stroke(top[np.r_[0:len(top) - 4:8, len(top) - 1]], (0.2, 0.9)), INK)
    last = len(INSIDE) - 1
    widths = np.interp(np.arange(len(INSIDE)), [0, 1, 4, 8, last - 1, last], [1, 3.4, 6, 6.8, 6.3, 4.4])
    curl.line(np.column_stack([INSIDE, widths]), INK)
    for part, ends in ((NOTCH, (0.7, 0.8)), (OUTSIDE, (0.8, 0.7)), (TIP, (0.7, 0.9))):
        curl.line(outline_stroke(part, ends), INK)
    curl.line(thinner(LOCK), INK)
    return Hanging(curl, HOOK), inside
