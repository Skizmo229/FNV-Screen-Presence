# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The ink lines of Victor that never move against each other, and which points belong to him and not to the wall.

Most lines are the traced ones. What moves (eyes, brows, mouth, cigarette, jaw) is taken out of them and drawn in the
other modules; a few lines around it are drawn anew here, because the traced ones end where something was taken out.
"""
from __future__ import annotations

from typing import NamedTuple

import numpy as np
from scipy import ndimage

from ..layer import SCALE, Layer, mask_of
from .tracing import traced_ink

# what is taken out of the traced lines
BROWS_AND_BRIM_EDGE = [
    (440, 326), (440, 300), (476, 300), (500, 312), (530, 336), (604, 361), (660, 350), (670, 362), (664, 392),
    (640, 414), (636, 398), (590, 398), (590, 372), (560, 361), (562, 384), (536, 386), (440, 384), (440, 336),
]
LEFT_EYE = [(466, 386), (532, 386), (534, 426), (520, 446), (476, 446), (464, 424)]
RIGHT_EYE_AND_NOSE_TOP = [(586, 396), (640, 396), (638, 446), (603, 447), (602, 462), (586, 462)]
MOUTH_AND_CIGARETTE = [
    (480, 484), (500, 484), (540, 505), (586, 506), (612, 489), (628, 480), (640, 480), (652, 484), (720, 500),
    (722, 550), (640, 545), (627, 526), (618, 520), (606, 524), (594, 548), (530, 550), (520, 524), (484, 500),
]
CREASE_BESIDE_MOUTH = [
    (585, 573), (585, 551), (599, 531), (611, 515), (620, 517), (611.5, 540), (604, 557), (597, 573),
]
TRACED_SMILE_FOLD = [(596, 455), (640, 484), (630, 506), (600, 474)]
TRACED_JAW = [
    (636, 424), (653, 424), (655, 452), (656, 474), (646, 484), (628, 540), (612, 598), (594, 602), (608, 540),
    (622, 520), (632, 480),
]
TAKEN_OUT = (
    BROWS_AND_BRIM_EDGE, LEFT_EYE, RIGHT_EYE_AND_NOSE_TOP, MOUTH_AND_CIGARETTE, CREASE_BESIDE_MOUTH, TRACED_SMILE_FOLD,
    TRACED_JAW,
)

# what is drawn anew, as brush lines
HAT_BRIM = [
    (425, 306.5, 7), (440, 311.2, 7), (450, 314.4, 7), (460, 318.2, 6.8), (470, 322.5, 6.5), (490, 330, 6),
    (512, 337.6, 6.5), (540, 349.4, 6.7), (560, 356.8, 6.5), (580, 363.2, 6.3), (600, 368.5, 5), (620, 371, 4.5),
    (640, 370, 3.5), (654, 366, 2.5),
]
JAW_RIGHT = [
    (643.6, 429, 1.2), (645, 436, 4), (646.8, 446, 6.3), (647.8, 456, 7.2), (647.6, 465, 7.5), (645, 476, 7.5),
    (639, 490, 7.5), (633, 503, 7.5), (626, 518, 7.5), (619, 538, 7.5), (612, 562, 7.5), (607, 584, 7.5), (602, 600, 7),
]
SMILE_FOLD = [(602, 461.5, 3), (610, 469, 6), (620, 477.5, 7), (628, 486, 7), (632.5, 495, 5.5), (634, 503, 3)]
NOSE_TOP = [
    (590.6, 401, 3), (591.4, 407, 5.6), (592.5, 415, 7), (593.6, 425, 7.5), (594.9, 435, 7.9), (595.8, 445, 7.7),
    (596.4, 455, 7.3), (596.6, 467, 7),
]
HAT_WING = [(646, 473.8, 6.5), (655, 470.4, 8.6), (664, 467.1, 8.6), (672, 464.2, 6.5)]
JAW_CORNER_LINE = [(586, 608, 6), (596, 606, 7), (603, 598, 7)]
HAIR_CORNER = [(424, 302), (442, 309), (452, 315), (449.5, 318.2), (440, 327), (430, 338.5), (424, 342)]
JAW_CORNER = [(599.5, 590), (607, 590), (606, 602), (597, 611), (588, 611.5)]

IN_THE_WALL = (4, 4)
WALL_BETWEEN_NECK_AND_NECKERCHIEF = ((411, 520), (409, 555))    # points in two small gaps that the wall shows through


class Outlines(NamedTuple):
    """All as large as a layer."""

    ink: np.ndarray             # a mask of the lines
    is_near_wall: np.ndarray    # the wall, and the outer edge of the lines beside it
    figure: np.ndarray          # a mask of him


def find_outlines(brightness: np.ndarray) -> Outlines:
    """The lines of the game's picture with our changes, and what they enclose."""
    ink = _with_new_lines(_without_moving_parts(traced_ink(brightness)))
    is_near_wall = ndimage.binary_dilation(_wall(ink), iterations=2)
    return Outlines(ink, is_near_wall, np.where(is_near_wall, ink, 1).astype(np.float32))


def _without_moving_parts(ink: np.ndarray) -> np.ndarray:
    """The traced lines, without what is drawn elsewhere."""
    ink = ink.copy()
    for outline in TAKEN_OUT:
        ink *= 1 - mask_of(outline)
    return ink


def _with_new_lines(ink: np.ndarray) -> np.ndarray:
    """The lines with the ones that are drawn anew here."""
    lines = Layer().fill(ink, 1)
    lines.lines((HAT_BRIM, JAW_RIGHT, SMILE_FOLD, NOSE_TOP, HAT_WING, JAW_CORNER_LINE), 1)
    lines.area(HAIR_CORNER, 1)
    lines.area(JAW_CORNER, 1)
    return lines.cover


def _wall(ink: np.ndarray) -> np.ndarray:
    """What isn't enclosed by lines: he is all that the wall can't reach."""
    region, _ = ndimage.label(ink < 0.5)
    is_wall = region == region[IN_THE_WALL]
    for x, y in WALL_BETWEEN_NECK_AND_NECKERCHIEF:
        gap = region[y * SCALE, x * SCALE]
        is_wall |= (region == gap) & (gap > 0)
    return is_wall
