# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Jane's eyes: open, half, shut, happy, stern, sad, lazy, wink.

The iris has the same size in all of them. Her upper lid with its lashes moves down as a whole, or turns; when she is
happy her cheeks push the lower lids up.
"""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ...acting.vocabulary import Gaze
from ..drawn_face import states_of_both_eyes
from ..layer import Layer, mask_of
from ..shapes import Points, curve, ellipse, joined
from .tones import EYE_WHITE, EYELID, GLINT, INK, IRIS, SKIN_LINE

IRIS_RADIUS = 14.5
LASH_LENGTH = 111               # from the outer to the inner end of the upper lid
HALF_LENGTH = 58
CHEEK_LIFT = 8                  # how far the lower lid goes up when she is happy
LID_DOWN = {"open": 0, "happy": 0, "half": 8, "lazy": 5}    # how far the upper lid comes down; see also _lid_down
LID_TILT = 9                    # the difference between its two ends when she is stern or sad


class _Eye(NamedTuple):
    """The drawings of one eye. Lines are (x, y, width)."""

    lashes: Points              # the line of the upper lid, from the outer corner to the inner one
    lower_line: Points
    lid: Points                 # the shaded area above the lashes
    iris: tuple[float, float]
    inward: int                 # the direction of her nose: 1 is to the right


LEFT_LASHES = [
    (350, 470, 2), (357, 476.5, 6), (370, 479.5, 8.5), (388, 480, 9), (406, 480, 9), (421, 481.5, 9), (434, 486, 9),
    (446, 494.5, 7.5), (455, 503.5, 4.5), (461, 510, 1.5),
]
RIGHT_LASHES = [
    (626, 470, 2), (619, 476.5, 6), (606, 479.5, 8.5), (590, 480, 9), (572, 480, 9), (557, 481.5, 9), (544, 486, 9),
    (531, 495, 7.5), (521, 504, 4.5), (513, 512, 1.5),
]
LEFT_LID = [
    (376, 478), (383, 467), (394, 461.5), (408, 460), (422, 463), (435, 471), (446, 483), (452, 495), (440, 489),
    (424, 483), (400, 480),
]
RIGHT_LID = [
    (602, 478), (595, 467), (584, 461.5), (570, 460), (556, 463), (543, 471), (532, 484), (525, 496), (537, 489),
    (554, 483), (578, 480),
]
EYES = (
    _Eye(
        LEFT_LASHES,
        [(382, 500, 1), (392, 508.5, 3), (403, 514, 4), (416, 516.5, 4), (429, 515, 2.6), (442, 512, 1)],
        LEFT_LID,
        iris=(414.5, 491.5),
        inward=1,
    ),
    _Eye(
        RIGHT_LASHES,
        [(596, 500, 1), (586, 508.5, 3), (575, 514, 4), (562, 516.5, 4), (549, 515, 2.6), (536, 512, 1)],
        RIGHT_LID,
        iris=(563.5, 491.5),
        inward=-1,
    ),
)

# the line of a shut eye: how far along the lid from the outer corner, how high, how wide
SHUT_ALONG = np.array([0, 0.05, 0.16, 0.32, 0.5, 0.68, 0.84, 1])
SHUT_Y = np.array([476, 484, 494, 503.5, 507.5, 507, 503, 497.5])
SHUT_WIDTHS = [1.5, 5, 7.5, 8.5, 8.5, 7.5, 5, 1.5]
# its lashes: where on the line, how far outwards and how far down they reach
SHUT_LASHES = [(0.1, -13, 7), (0.2, -11, 11), (0.31, -8, 13), (0.43, -4, 13), (0.55, 0, 11)]


def draw_eyes(state: str, gaze: Gaze = (0, 0)) -> Layer:
    """Both eyes. gaze: how far the pupils are moved to the right and down."""
    layer = Layer()
    for eye, how in zip(EYES, states_of_both_eyes(state)):
        if how == "shut":
            _paint_shut(layer, eye)
        else:
            _paint_open(layer, eye, how, gaze)
    return layer


def _paint_shut(layer: Layer, eye: _Eye) -> None:
    """The lid has come down to the lower lashes."""
    (x, _), inward = eye.iris, eye.inward
    line_x = eye.lashes[0][0] + inward * (1 + 107 * SHUT_ALONG)
    line = np.column_stack([line_x, SHUT_Y, SHUT_WIDTHS])
    lid_top = [
        (x + inward * 40, 493), (x + inward * 24, 473), (x - inward * 2, 462), (x - inward * 30, 467),
        (x - inward * 50, 478),
    ]
    crease = [
        (x + inward * 34, 484, 1), (x + inward * 12, 470, 2), (x - inward * 14, 466, 2), (x - inward * 40, 475, 1),
    ]
    layer.area(joined(curve(line[1:, :2]), curve(lid_top)), EYELID + 22, 0.6)
    layer.line(crease, EYELID - 16, 0.6)
    for along, outward, down in SHUT_LASHES:
        root_x, root_y = np.interp(along, SHUT_ALONG, line_x), np.interp(along, SHUT_ALONG, SHUT_Y)
        layer.line([
            (root_x, root_y, 4.5),
            (root_x + inward * outward * 0.45, root_y + down * 0.62, 3),
            (root_x + inward * outward, root_y + down, 1),
        ])
    layer.line(line)


def _lid_down(state: str, along: np.ndarray) -> np.ndarray:
    """How far each point of the upper lid comes down. along: 0 at the outer corner, 1 at the inner one."""
    if state == "stern":
        return LID_TILT * (along - 0.45)
    if state == "sad":
        return LID_TILT * (0.45 - along) + 2
    return LID_DOWN[state] + 0 * along


def _paint_open(layer: Layer, eye: _Eye, state: str, gaze: Gaze) -> None:
    """An eye in any state but shut."""
    lashes, lower_line, lid = (np.array(points, float) for points in (eye.lashes, eye.lower_line, eye.lid))
    corner_x = lashes[0, 0]
    down = _lid_down(state, ((lashes[:, 0] - corner_x) * eye.inward / LASH_LENGTH).clip(0, 1))
    lashes[:, 1] += down
    lid[:, 1] += np.interp((lid[:, 0] - corner_x) * eye.inward / LASH_LENGTH, [0, 1], [down[0], down[-1]]) * 0.75
    if state == "happy":
        lower_line[:, 1] -= CHEEK_LIFT

    # the white, between the lids
    upper = curve(lashes[:, :2])
    upper = upper[(upper[:, 0] - eye.iris[0]) * -eye.inward < HALF_LENGTH]
    inside = mask_of(joined(upper, curve(lower_line[:, :2])[::-1]))
    layer.fill(inside, EYE_WHITE)
    _paint_iris(layer, eye.iris[0] + gaze[0], eye.iris[1] + gaze[1], inside)

    layer.area(curve(lid, closed=True), EYELID, 0.6)
    x, inward = eye.iris[0], eye.inward
    if state == "happy":
        lower_line[:, 2] *= 1.35
        crease = [(x - inward * 26, 517, 1), (x - inward * 6, 523, 2.4), (x + inward * 16, 521, 1)]
        layer.line(crease, SKIN_LINE - 24, 0.6)
    layer.line(lashes)
    x, y = lashes[0, :2]        # the lashes at the outer corner
    layer.line([(x + inward * 5, y + 5, 5), (x - inward * 0.5, y + 0.5, 3.6), (x - inward * 4, y - 5, 1)])
    layer.line(lower_line)


def _paint_iris(layer: Layer, x: float, y: float, inside: np.ndarray) -> None:
    """The iris with the pupil and a light in it."""
    layer.area(ellipse(x, y, IRIS_RADIUS, IRIS_RADIUS), INK + 14, 0, inside)
    layer.area(ellipse(x, y + 1.2, IRIS_RADIUS - 3.2, IRIS_RADIUS - 3.4), IRIS, 0.8, inside)
    layer.area(ellipse(x, y - 0.5, 6.2, 6.2), INK, 0.6, inside)
    layer.area(ellipse(x - 4.6, y - 1.2, 2.6, 2.3), GLINT, 0.3, inside)
