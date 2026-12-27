# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The soldier's eyes: wide, open, half, shut, happy, stern, sad, lazy, wink.

They always have the same size; lids and cheeks cover more or less of them. Only the upper lids have a line, as in the
original. The far eye, on the left, is a little narrower.
"""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ...acting.vocabulary import Gaze
from ..drawn_face import LEFT, RIGHT, Point, states_of_both_eyes
from ..layer import Layer, mask_of
from ..shapes import Points, curve, ellipse, joined, with_widths
from ..uniformed_mouth import INK
from .tones import EYE_WHITE, SKIN_SOFT

PUPIL_HEIGHT = 10.2             # half of it, for both eyes
GLINT = 254                     # the light in his pupil
SOCKET_DEPTH = ([0, 0.2, 0.5, 0.8, 1], [6, 19, 24, 19, 5])      # of the shadow above the lid, from the outer end on


class _Eye(NamedTuple):
    """The drawings of one eye, from the left to the right."""

    lid: Points                 # the line of the upper lid
    lower_edge: Points          # of the white; it has no line of its own
    pupil: Point
    pupil_width: float          # half of it
    shut_down: list[float]      # how far the lower edge goes down when it becomes the line of the shut eye
    cheek: Points               # the lower lid when he's happy


LEFT_LID = [
    (338, 478.5, 2.5), (344, 474.5, 5.5), (353, 473, 6), (368, 476.5, 6), (387, 483, 6), (406, 490, 5.5),
    (424, 495.5, 1.8),
]
RIGHT_LID = [
    (516, 491.5, 1.8), (534, 489, 5), (555, 484, 5.8), (575, 477, 6.5), (592, 469, 7), (606, 465, 7), (618, 467.5, 6.5),
    (628, 474.5, 2.5),
]
LEFT_LOWER_EDGE = [(338, 479), (345, 488), (357, 496), (372, 501.5), (388, 503.5), (404, 502), (424, 496)]
RIGHT_LOWER_EDGE = [
    (516, 492), (532, 496.5), (552, 499), (572, 500), (592, 499.5), (608, 496.5), (621, 489), (628.5, 475),
]
LEFT_CHEEK = [(341, 485.5), (355, 491.5), (372, 494), (390, 495.5), (408, 497.5), (425, 498.5)]
RIGHT_CHEEK = [
    (515, 493.5), (532, 493.5), (552, 493), (572, 492.5), (591, 490.5), (607, 486), (619, 480), (629, 473.5),
]
EYES = (
    _Eye(LEFT_LID, LEFT_LOWER_EDGE, (390.5, 492.5), 9.6, [1, 0, -1, -1, -1, -0.5, 0.5], LEFT_CHEEK),
    _Eye(RIGHT_LID, RIGHT_LOWER_EDGE, (577, 488.5), 10.2, [0, -0.5, -1, -1, -1, -0.5, 1.5, 8], RIGHT_CHEEK),
)

# how far the upper lids are moved down, at the outer end, in the middle and at the inner end
LIDS_DOWN = {
    "wide": (-3, -9, -8),
    "open": (0, 0, 0),
    "half": (4, 10, 4),
    "lazy": (3, 7.5, 2),
    "stern": (0, 5, 3),
    "sad": (10, 5, -9),
    "happy": (0, -2.5, -2.5),
}
LOOKS_DOWN = {"half": 2, "lazy": 2, "stern": 1.5, "sad": 1, "wide": -1.5}


def draw_eyes(state: str, gaze: Gaze, skin: np.ndarray) -> Layer:
    """Both eyes. gaze: how far his pupils are moved to the right and down. skin: a mask of the skin of his face."""
    layer = Layer()
    for side, how in zip((LEFT, RIGHT), states_of_both_eyes(state)):
        eye = EYES[side]
        lid = np.array(eye.lid, float)
        along = (lid[:, 0] - lid[0, 0]) / (lid[-1, 0] - lid[0, 0])
        if side == RIGHT:
            along = 1 - along                       # always from the outer to the inner end
        # the skin over his eyes is in the shadow of his brows
        above = lid[:, :2] - np.column_stack([0 * along, np.interp(along, *SOCKET_DEPTH)])
        layer.area(joined(lid[:, :2] + (0, 1), above[::-1]), SKIN_SOFT, 2.6, skin)
        if how == "shut":
            _paint_shut(layer, eye, lid)
            continue
        lid[:, 1] += np.interp(along, [0, 0.5, 1], LIDS_DOWN[how])
        _paint_open(layer, eye, lid, how, gaze)
    return layer


def _paint_shut(layer: Layer, eye: _Eye, lid: np.ndarray) -> None:
    """The lid has come down to the lower edge of the eye."""
    line = np.array(eye.lower_edge, float)
    line[:, 1] += eye.shut_down
    layer.area(joined(lid[:, :2] - (0, 3), line[::-1]), SKIN_SOFT, 0.5)
    layer.line(with_widths(line, [0, 0.2, 0.5, 0.8, 1], [1.6, 5.6, 7.2, 5.6, 1.6]))
    crease = with_widths(lid[1:-1, :2] + (0, 6), [0, 0.5, 1], [1.4, 3, 1.4])
    layer.line(crease, SKIN_SOFT - 56, 0.5)


def _paint_open(layer: Layer, eye: _Eye, lid: np.ndarray, state: str, gaze: Gaze) -> None:
    """An eye whose lid is already where it belongs for this state."""
    upper_edge, lower_edge = curve(lid)[:, :2], curve(eye.lower_edge)
    inside = mask_of(joined(upper_edge, lower_edge[::-1]))
    if state == "happy":        # his cheek pushes the lower lid up
        cheek = curve(eye.cheek)
        left, right = lower_edge[0, 0], lower_edge[-1, 0]
        inside = inside * (1 - mask_of(joined(cheek, [(right + 9, 530), (left - 9, 530)])))
    layer.fill(inside, EYE_WHITE)
    if state != "happy":        # nothing cuts the pupil off below, as the lower lids have no line
        inside = mask_of(joined(upper_edge, (lower_edge + (0, 9))[::-1]))
    # as in the original: a black disc with one light in it
    x, y = eye.pupil[0] + gaze[0], eye.pupil[1] + gaze[1] + LOOKS_DOWN.get(state, 0)
    layer.area(ellipse(x, y, eye.pupil_width, PUPIL_HEIGHT), INK, 0, inside)
    layer.area(ellipse(x - 2.8, y - 0.8, 2.6, 2.9), GLINT, 0, inside)
    layer.line(lid)
    if state == "happy":
        layer.line(with_widths(cheek[::6], [0, 0.2, 0.5, 0.8, 1], [1.2, 4, 5, 4, 1.2]))
    elif state == "wide":       # a fine line under them
        layer.line(with_widths(lower_edge[::6], [0, 0.25, 0.5, 0.75, 1], [1, 2.4, 3, 2.4, 1]), INK + 40, 0.3)
