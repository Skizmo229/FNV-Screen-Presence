# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Marilyn's brows. Sorrow lifts mostly the inner end; the end of the right one is under her curl."""
from __future__ import annotations

import numpy as np

from ...acting.vocabulary import Brow
from ..layer import Layer
from ..shapes import moved
from .sides import PLACINGS
from .tones import INK

TURNS_DEG = {-2: -22, -1: -11, 0: 0, 1: 5, 2: 10}       # five ways to hold a brow: from sorrow to anger
LEFT_BROW = [
    (371.5, 446.5, 1), (380, 436.8, 4.5), (389, 428.6, 7.2), (399, 424.6, 9), (412, 424.6, 10.2), (426, 428, 10.8),
    (440, 433.8, 10.8), (455, 441, 9.6), (467, 447.8, 7), (479, 456, 1.2),
]
OUTER_X, LENGTH = 371.5, 107
MIDDLE = (425, 432)         # it turns around this point


def draw_brow(side: int, brow: Brow) -> Layer:
    """One of her brows."""
    turn = TURNS_DEG[brow.turn]
    bend = min(turn, 0)
    line = np.array(LEFT_BROW, float)
    inward = ((line[:, 0] - OUTER_X) / LENGTH).clip(0, 1)       # 0 at her temple, 1 at her nose
    line[:, 1] += 1.15 * bend * inward ** 1.5
    return Layer().line(PLACINGS[side](moved(line, 0, -brow.up, turn - bend, MIDDLE)), INK + 4)
