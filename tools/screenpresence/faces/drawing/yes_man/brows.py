# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Yes Man's brows. Each turn has a drawing of its own; the right brow is the mirror image of the left one."""
from __future__ import annotations

import numpy as np

from ...acting.vocabulary import Brow
from ..drawn_face import LEFT
from ..layer import Layer
from ..shapes import mirrored
from .lines import INK, MIDDLE_X

# the left brow from its outer end, for each turn: from sorrow over the original (0) to anger
LEFT_BROW = {
    -2: [
        (337, 268, 1.5), (347, 250, 6), (362, 233, 9.5), (381, 216.5, 11), (400, 204, 9.5), (416, 196, 5.5),
        (430, 191.5, 1.5),
    ],
    -1: [
        (343, 268, 1.5), (355, 252, 6), (371, 237, 9.5), (390, 224, 11), (410, 214, 9.5), (425, 208, 5),
        (435, 205, 1.5),
    ],
    0: [
        (347, 273, 1.5), (357, 254, 6), (371, 238, 9.5), (388, 226.5, 11), (406, 221.5, 9.5), (421, 221.5, 5.5),
        (433, 224, 1.5),
    ],
    1: [
        (337, 226, 1.5), (353, 217.5, 6.5), (372, 214, 10.5), (392, 217.5, 12), (411, 226, 10.5), (425, 236.5, 6.5),
        (436, 247, 1.5),
    ],
    2: [
        (334, 208, 1.5), (350, 204.5, 7), (370, 207, 11.5), (391, 215.5, 13.5), (412, 229, 12), (428, 242, 7.5),
        (438, 252, 1.5),
    ],
}


def draw_brow(side: int, brow: Brow) -> Layer:
    """One of his brows."""
    line = np.array(LEFT_BROW[brow.turn], float)
    line[:, 1] -= brow.up
    return Layer().line(line if side == LEFT else mirrored(line, MIDDLE_X), INK)
