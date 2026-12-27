# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The police robot's eyes, of which only the lower half shows under the visor, and his brows, which hide behind it.

His eyes have the same size in every state: open, half, shut, happy, stern, sad, lazy, wink. Lids and cheeks cover more
or less of them.
"""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ...acting.vocabulary import Brow, Gaze
from ..drawn_face import states_of_both_eyes
from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, joined, moved, with_widths
from ..uniformed_mouth import INK
from .tones import EYE_WHITE, GLINT, IRIS, SKIN_SHADOW

IRIS_RADIUS = 11
LID = SKIN_SHADOW - 14          # the tone of his lids
BEHIND_VISOR_Y = 470            # the eyes go on up to there
CHEEK_Y = 526.5                 # where the lower lid cuts the eye off when he is happy
LOOKS_DOWN = {"half": 9, "lazy": 9, "stern": 4, "sad": 4}   # under a lid that hangs he looks a little further down

LEFT_EYE = [
    (396, 494, 5), (397.5, 508, 6), (403.5, 523, 6.5), (412.5, 534, 6.5), (424, 540, 7), (437, 542, 7), (450, 539, 7),
    (462, 531.5, 6.5), (471, 520, 6.5), (476, 507, 6), (477, 494, 5),
]
RIGHT_EYE = [
    (533, 494, 5), (534, 507, 6), (540, 521, 6.5), (550, 533, 6.5), (563, 540, 7), (577, 541.5, 7), (591, 536.5, 7),
    (602.5, 527, 6.5), (610, 514, 6), (613, 500, 5.5), (613, 494, 5),
]
EYES = ((LEFT_EYE, (435.5, 513)), (RIGHT_EYE, (574, 514)))      # the line around each, and the middle of its iris


class _Lid(NamedTuple):
    """How low an upper lid hangs at its outer and its inner end, and how far its middle is below a straight line."""

    outer_y: float
    inner_y: float
    sag: float


LIDS = {
    "half": _Lid(521, 521, 2.5),
    "lazy": _Lid(517.5, 519.5, 2.5),
    "stern": _Lid(505, 527, -1),
    "sad": _Lid(528, 507, -1),
}

TURNS_DEG = {-2: -17, -1: -9, 0: 0, 1: 9, 2: 17}    # how his brows are turned: from sorrow to anger
# the brows' lines, the points they turn around, and the direction that looks angrier
BROWS = (
    ([(393, 501, 6), (403, 498, 11), (420, 496, 14), (440, 496.5, 14), (460, 499, 13), (477, 503, 8)], (430, 499), 1),
    ([(533, 503, 8), (550, 499, 13), (570, 496.5, 14), (590, 496, 14), (607, 498, 11), (617, 501, 6)], (580, 499), -1),
)


def draw_eyes(state: str, gaze: Gaze = (0, 0)) -> Layer:
    """Both eyes. gaze: how far his pupils are moved to the right and down."""
    layer = Layer()
    for side, ((line, iris), how) in enumerate(zip(EYES, states_of_both_eyes(state))):
        line = np.array(line, float)
        white = joined(curve(line), [(line[-1, 0], BEHIND_VISOR_Y), (line[0, 0], BEHIND_VISOR_Y)])
        inside = mask_of(white)
        layer.fill(inside, EYE_WHITE)
        _paint_iris(layer, iris[0] + gaze[0], iris[1] + gaze[1] + LOOKS_DOWN.get(how, 0), inside)
        if how == "shut":
            _paint_shut(layer, line, white, iris[0])
        elif how == "happy":
            _paint_cheek(layer, line, white, iris[0])
        else:
            if how in LIDS:
                _paint_lid(layer, line, LIDS[how], side, inside)
            layer.line(line)
    return layer


def _paint_iris(layer: Layer, x: float, y: float, inside: np.ndarray) -> None:
    """The iris with the pupil and a light in it."""
    layer.area(ellipse(x, y, IRIS_RADIUS, IRIS_RADIUS), INK, 0, inside)
    layer.area(ellipse(x, y, IRIS_RADIUS - 4, IRIS_RADIUS - 4), IRIS, 1, inside)
    layer.area(ellipse(x, y, 4.2, 4.2), INK, 0.4, inside)
    layer.area(ellipse(x - 4.2, y + 3, 2.4, 2.2), GLINT, 0.3, inside)


def _paint_lid(layer: Layer, line: np.ndarray, lid: _Lid, side: int, inside: np.ndarray) -> None:
    """The upper lid, down to its line."""
    left_y, right_y = (lid.outer_y, lid.inner_y) if side == 0 else (lid.inner_y, lid.outer_y)
    left, right = (line[0, 0] - 6, left_y), (line[-1, 0] + 6, right_y)
    middle = ((left[0] + right[0]) / 2, (left[1] + right[1]) / 2 + lid.sag)
    layer.area(joined(curve([left, middle, right]), [(right[0], 465), (left[0], 465)]), LID, 0.3, inside)
    layer.line([(*left, 5), (*middle, 6), (*right, 5)], INK, 0, inside)


def _paint_shut(layer: Layer, line: np.ndarray, white: np.ndarray, iris_x: float) -> None:
    """The shut eye: a lid over all of it, its line and a crease."""
    layer.area(white, LID)
    layer.line(with_widths(line[2:-2], [0, 0.2, 0.5, 0.8, 1], [1.6, 5.8, 7.6, 5.8, 1.6]))
    crease = [
        (line[2, 0] + 6, 512, 1.5), (iris_x - 8, 519, 3), (iris_x + 8, 519, 3), (line[-3, 0] - 6, 512, 1.5),
    ]
    layer.line(crease, SKIN_SHADOW - 24, 0.6)


def _paint_cheek(layer: Layer, line: np.ndarray, white: np.ndarray, iris_x: float) -> None:
    """His cheek pushes the lower lid up."""
    outline = curve(line)
    is_covered = outline[:, 1] > CHEEK_Y
    first, last = np.argmax(is_covered), len(is_covered) - np.argmax(is_covered[::-1]) - 1
    left, right = outline[first, 0], outline[last, 0]
    lid = curve([
        (left, 527), ((left + iris_x) / 2 - 1, 523), (iris_x, 521.5), ((right + iris_x) / 2 + 1, 523), (right, 527),
    ])
    middle = np.array([(line[0, 0] + line[-1, 0]) / 2, 505])
    around = mask_of(middle + (white - middle) * 1.13)      # only where his eye was
    cheek = joined(lid, [(right + 9, 527), (right + 9, 552), (left - 9, 552), (left - 9, 527)])
    layer.area(cheek, SKIN_SHADOW, 0.3, around)
    for half in (outline[:first + 1], outline[last:][::-1]):        # from under the visor down to the lid
        places = np.unique(np.linspace(0, len(half) - 1, 6).astype(int))
        layer.line(with_widths(half[places], [0, 1], [5, 4.4]))
    edge = joined([(left - 5, 529.5)], lid[::5], lid[-1:], [(right + 5, 529.5)])
    layer.line(with_widths(edge, [0, 0.1, 0.25, 0.75, 0.9, 1], [1.2, 4.6, 6, 6, 4.6, 1.2]))


def draw_brows(brows: Brow) -> Layer:
    """Both brows, which always move together."""
    layer = Layer()
    turn = TURNS_DEG[brows.turn]
    for line, middle, direction in BROWS:
        layer.line(moved(line, 0, -brows.up, turn * direction, middle), INK + 6)
    return layer
