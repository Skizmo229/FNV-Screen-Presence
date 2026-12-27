# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Muggy's brows. Each turn has a drawing of its own. They have a light edge, or they would be lost in front of the
coffee."""
from __future__ import annotations

import numpy as np

from ...acting.vocabulary import Brow
from ..layer import Layer
from .tones import CUP, INK

LIGHT_EDGE = 8                  # how much wider the light edge is than the brow

# from the outer end, for each turn: from sorrow over the original (0) to anger
LEFT_BROW = {
    -2: [(434, 432, 1.5), (447, 415, 7), (466, 399, 10.5), (488, 385, 10.5), (508, 376, 7), (523, 372, 1.5)],
    -1: [(440, 424, 1.5), (450, 404, 7), (466, 388, 10.5), (488, 376, 11), (508, 371, 8), (524, 371, 1.5)],
    0: [(446, 412, 1.5), (453, 395, 7), (466, 380, 10.5), (487, 369, 11.5), (508, 368, 9), (527, 377, 1.5)],
    1: [(440, 390, 1.5), (453, 381, 7.5), (471, 378, 11), (491, 384, 12), (510, 396, 9.5), (525, 411, 1.5)],
    2: [(434, 387, 1.5), (450, 383, 8.5), (470, 387, 12.5), (492, 398, 13.5), (512, 413, 10.5), (528, 431, 1.5)],
}
RIGHT_BROW = {
    -2: [(735, 497, 1.5), (730, 480, 6.5), (718, 463, 9.5), (701, 449, 9.5), (685, 440, 6.5), (672, 436, 1.5)],
    -1: [(733, 495, 1.5), (730, 475, 6.5), (720, 457, 9.5), (704, 446, 10), (688, 441, 6.5), (674, 441, 1.5)],
    0: [(731, 491, 1.5), (729, 471, 7), (720, 453, 10), (705, 444, 10.5), (690, 445, 7), (678, 452, 1.5)],
    1: [(742, 474, 1.5), (731, 463, 7), (715, 457, 10.5), (697, 461, 11), (681, 471, 8), (669, 484, 1.5)],
    2: [(745, 473, 1.5), (732, 465, 8), (714, 464, 12), (695, 472, 12.5), (678, 486, 9.5), (665, 503, 1.5)],
}


def draw_brow(side: int, brow: Brow) -> Layer:
    """One of his brows."""
    line = np.array((LEFT_BROW, RIGHT_BROW)[side][brow.turn], float)
    line[:, 1] -= brow.up
    return Layer().line(line + (0, 0, LIGHT_EDGE), CUP, 0.4).line(line, INK)
