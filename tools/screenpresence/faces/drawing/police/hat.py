# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The police robot's hat: a cap with a badge, and a black visor that shines."""
from __future__ import annotations

import numpy as np

from ..layer import Layer, mask_of, picture_grid
from ..shapes import curve, ellipse, even_stroke, smooth_outline
from ..uniformed_mouth import INK
from .badge import paint_badge
from .tones import CAP, CAP_LIGHT, VISOR, VISOR_BAND, VISOR_SHINE

# the outline of the cap, in pieces that meet
CAP_LEFT = [(506, 185), (440, 201.5), (380, 216.5), (340, 225), (299, 230.5)]
CAP_LEFT_UPPER = [(299, 230.5), (270, 257), (235, 291), (205, 321), (194.5, 340)]
CAP_LEFT_LOWER = [(194.5, 340), (204, 358), (220, 377), (240, 394), (262, 408.5), (282, 417), (304, 423)]
CAP_RIGHT = [(506, 185), (560, 199.5), (620, 215), (670, 226), (710, 231)]
CAP_RIGHT_UPPER = [(710, 231), (736, 259), (768, 294), (800, 325), (814.5, 340)]
CAP_RIGHT_LOWER = [(814.5, 340), (807, 357), (791, 375), (770, 392), (747, 407), (727, 416.5), (706, 423)]
CAP_BEHIND_VISOR = [(706, 423), (640, 400), (505, 380), (370, 400), (304, 423)]
SEAM_LEFT = [(302, 243, 2), (310, 263, 4.5), (322, 286, 5.5), (340, 313, 5.5), (358, 337, 5.5), (376, 357, 5.5)]
SEAM_RIGHT = [(708, 243, 2), (701, 260, 4.5), (688, 283, 5.5), (670, 311, 5.5), (652, 335, 5.5), (635, 355, 5.5)]
# cloth that catches a little light: ellipses with their middle and their radii
CLOTH_LIGHT = [(395, 262, 60, 26), (630, 262, 50, 24), (255, 330, 26, 34), (752, 330, 24, 32)]
CLOTH_SHADE = ellipse(505, 336, 205, 30)

VISOR_LINE = [
    (302, 430), (303, 413), (314, 395), (339, 371.5), (371, 356.5), (402, 347.5), (435, 340.5), (468, 336.5),
    (505, 335), (542, 336.5), (574, 341.5), (606, 349.5), (639, 361), (668, 376), (694, 396), (706, 414), (707, 432),
    (706, 450), (699, 466), (683, 481), (664, 491.5), (640, 500.5), (612, 506.5), (580, 510.5), (540, 513),
    (505, 513.5), (466, 512.5), (430, 511), (400, 508.5), (374, 501.5), (350, 490), (328, 475.5), (311, 463),
    (303, 449),
]
SHINE_LINE = [
    (373, 361), (401, 354), (434, 346.5), (436.5, 366), (441, 389), (448, 413), (457, 440), (467, 466), (478, 489),
    (487, 507), (460, 506), (430, 504), (402, 501), (391, 488), (382, 465), (376, 438), (373, 410), (372, 385),
]
SHINE_CORNERS = (0, 2, 9, 12)
BAND_UPPER = [
    (310, 429, 3), (328, 418.5, 5), (350, 408, 5.5), (375, 399, 5.5), (404, 392, 5.5), (436, 387, 5.5),
    (468, 384.5, 5.5), (505, 384, 5.5), (542, 385.5, 5.5), (580, 389.5, 5.5), (618, 397, 5.5), (652, 408, 5.5),
    (680, 420.5, 5), (699, 431.5, 3),
]
BAND_LOWER = [
    (317, 446, 3), (340, 435, 5), (372, 422.5, 5.5), (404, 414.5, 5.5), (440, 409, 5.5), (470, 406.5, 5.5),
    (505, 405.5, 5.5), (540, 407, 5.5), (580, 412, 5.5), (618, 419.5, 5.5), (650, 429, 5.5), (674, 439, 5),
    (692, 448, 3),
]
GLOW_LEFT = [
    (306, 418), (318, 400), (331, 389), (331, 408), (334, 428), (340, 450), (347, 468), (354, 484), (338, 477),
    (320, 464), (308, 450),
]
GLOW_RIGHT = [
    (704, 418), (694, 402), (682, 391), (681.5, 410), (678, 430), (671, 452), (664, 470), (656, 486), (674, 479),
    (692, 464), (703, 449),
]


HAT_MIDDLE = (505, 470)             # it turns around this point


def draw_hat() -> Layer:
    """The hat, sitting straight."""
    hat = Layer()
    _paint_cap(hat)
    _paint_visor(hat)
    paint_badge(hat)
    return hat


def _paint_cap(hat: Layer) -> None:
    """The cap with its seams."""
    outline = smooth_outline(CAP_LEFT[::-1], CAP_RIGHT, CAP_RIGHT_UPPER, CAP_RIGHT_LOWER, CAP_BEHIND_VISOR,
                             CAP_LEFT_LOWER[::-1], CAP_LEFT_UPPER[::-1])
    inside = mask_of(outline)
    hat.area(outline, CAP)
    for x, y, radius_x, radius_y in CLOTH_LIGHT:
        hat.area(ellipse(x, y, radius_x, radius_y), CAP_LIGHT, 14, inside)
    hat.area(CLOTH_SHADE, CAP - 20, 12, inside)
    hat.lines((SEAM_LEFT, SEAM_RIGHT))
    for piece in (CAP_LEFT, CAP_LEFT_UPPER, CAP_LEFT_LOWER, CAP_RIGHT, CAP_RIGHT_UPPER, CAP_RIGHT_LOWER):
        hat.line(even_stroke(piece, 5.5, ends=(0.9, 0.9)), INK)


def _paint_visor(hat: Layer) -> None:
    """The visor with its shine and the bands on it."""
    outline = curve(VISOR_LINE, closed=True)
    inside = mask_of(outline)
    hat.area(outline, VISOR)
    for glow in (GLOW_LEFT, GLOW_RIGHT):
        hat.area(curve(glow, closed=True), 48, 1, inside)
    shine = curve(SHINE_LINE, closed=True, corners=SHINE_CORNERS)
    in_shine = mask_of(shine)
    bands = (BAND_UPPER, BAND_LOWER)
    hat.lines(bands, VISOR_BAND, 0.3, inside)
    # the shine is darker at its edges; the bands are seen through it
    middle = np.mean(shine, 0)
    hat.area(shine, VISOR_SHINE - 30, 0.6, inside)
    hat.area(middle + (shine - middle) * (0.84, 0.985), VISOR_SHINE, 2, inside * in_shine)
    hat.lines(bands, VISOR_BAND, 0.5, inside * in_shine)
    # all around it; the second line closes the first, as a line mustn't cross itself
    for piece in (VISOR_LINE, VISOR_LINE[-3:] + VISOR_LINE[:3]):
        hat.line(even_stroke(piece, 6), INK)


def turned_hat(hat: Layer, turn_deg: float) -> Layer:
    """The hat, turned around its middle.

    Every point is taken from where it would go, seen backwards, which isn't exactly the turn back: the hat gets smaller
    by 0.2 % at 2.5 degrees and by 0.8 % at 5. That can't be seen. Layer.turned is exact, but would change the file.
    """
    if not turn_deg:
        return hat
    x, y = picture_grid()
    turn = np.radians(turn_deg)
    cos, sin = float(np.cos(turn)), float(np.sin(turn))
    right, down = x - HAT_MIDDLE[0], y - HAT_MIDDLE[1]
    return hat.bent(right * (1 - cos) - down * sin, right * sin + down * (1 - cos))
