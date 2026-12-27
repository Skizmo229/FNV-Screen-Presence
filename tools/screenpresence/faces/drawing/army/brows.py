# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The soldier's bushy brows, the creases between them, and the wrinkles above them.

His usual look is a scowl. Two drawings of each brow, the scowl and sorrow, are mixed for everything between them.
"""
from __future__ import annotations

import numpy as np
from scipy import ndimage

from ...acting.vocabulary import Brow
from ..layer import Layer
from ..shapes import between, stroke
from ..uniformed_mouth import INK

# the scowl and the sorrow of each brow, as very wide brush lines
SCOWL_LEFT = [
    (308.5, 456.5, 4), (310.7, 455.2, 14.5), (315, 453, 23.5), (321.5, 450, 30.5), (330, 447, 35), (341, 444, 38),
    (354, 440, 37), (369, 442, 33), (384, 450, 28.5), (399, 461, 24), (413, 470.5, 18.5), (425.5, 474.5, 11.5),
    (432.5, 469.5, 6), (436, 461.5, 1.8),
]
SORROW_LEFT = [
    (312.5, 472, 4), (314.6, 470.3, 13), (318, 467.5, 19.5), (324, 463, 25), (331.5, 457, 29), (341, 449.5, 32.5),
    (353, 443, 33), (369, 436.5, 31), (385, 430.5, 28), (400, 425.5, 23.5), (413, 422, 18), (424, 420, 12),
    (431, 421, 7), (437, 424, 1.8),
]
SCOWL_RIGHT = [
    (488.5, 452, 1.8), (493, 459.5, 6), (500, 465.5, 12.5), (512, 462.5, 19), (526, 453, 26), (543, 441, 34),
    (562, 430, 41), (585, 422.5, 40), (608, 424, 37), (629, 431.5, 31), (641, 436, 26.5), (649.5, 439.3, 21),
    (654.7, 441.3, 13), (657, 442.3, 4),
]
SORROW_RIGHT = [
    (486, 419, 1.8), (492, 415.5, 7), (500, 414.5, 13), (512, 415, 19), (527, 417.5, 26), (545, 421.5, 33),
    (565, 427.5, 38), (587, 435.5, 37), (609, 445, 34), (629, 455.5, 28), (640, 462.3, 24), (648, 467.4, 19),
    (653, 470.6, 12), (655.3, 472, 4),
]
BROWS = ((SCOWL_LEFT, SORROW_LEFT), (SCOWL_RIGHT, SORROW_RIGHT))
SORROW_SHARE = {-2: 1.0, -1: 0.55, 0: 0.0, 1: -0.05, 2: -0.1}       # for each turn; below 0 he looks angrier still

# between his brows: how it creases when they're down, and when they go up in sorrow
FROWN_CREASES = [
    [(441, 429, 1.5), (441.5, 442, 5), (446, 460, 1.5)],
    [(472.5, 417, 1.5), (463.5, 431, 5), (457, 446, 7), (461.5, 461.5, 7), (468, 471, 5), (476.5, 481.5, 1.5)],
]
SORROW_CREASES = [
    [(448, 441, 1.5), (451, 451, 4.5), (450, 462, 1.5)],
    [(470, 439, 1.5), (466, 450, 5), (467.5, 463, 1.5)],
]
SORROW_CREASES_FROM = 0.3       # share of sorrow

WRINKLED_ABOVE = 8              # his forehead is wrinkled when his brows are up further than this
WRINKLES = [
    [(364, 407, 1.3), (382, 402.5, 3.6), (402, 401.5, 3.6), (422, 404, 1.3)],
    [(476, 405, 1.3), (498, 401.5, 3.6), (521, 402.5, 3.6), (541, 406, 1.3)],
]


def draw_brows(brows: Brow) -> Layer:
    """Both brows, which always move together, and the creases between them."""
    layer = Layer()
    share = SORROW_SHARE[brows.turn]
    raised = (0, brows.up, 0)
    for crease in FROWN_CREASES if share < SORROW_CREASES_FROM else SORROW_CREASES:
        layer.line(np.array(crease, float) - raised)
    for scowl, sorrow in BROWS:
        outline = stroke(between(scowl, sorrow, share) - raised)
        # smoothed, so that it is rounded evenly at the outer end
        layer.area(ndimage.gaussian_filter1d(outline, 2.6, axis=0, mode="wrap"), INK)
    return layer


def draw_wrinkles() -> Layer:
    """The wrinkles on his forehead. They are seen while his brows are up further than WRINKLED_ABOVE."""
    return Layer().lines(WRINKLES, INK + 40)
