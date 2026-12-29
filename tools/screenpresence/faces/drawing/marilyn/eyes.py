# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Marilyn's eyes: heavy lids, long lashes that end in a wing. Her iris has the same size in every state."""
from __future__ import annotations

import numpy as np

from ...acting.vocabulary import Gaze
from ..drawn_face import RIGHT, SIDES, states_of_both_eyes
from ..layer import BLACK, Layer, mask_of
from ..shapes import curve, ellipse, joined
from .sides import PLACINGS, Placing
from .tones import EYE_WHITE, EYELID, GLINT, INK, IRIS, SKIN_SHADE

# all of this is her left eye. The upper lid with its lashes; the outer corner comes first
LASHES = [
    (372, 460, 1), (381, 465.6, 5.2), (393, 467.6, 7.8), (408, 466.8, 9), (424, 466.2, 9.8), (440, 467, 9.6),
    (453, 470.4, 8.4), (465, 476.2, 6.2), (474, 482.2, 3.8), (481.5, 487.8, 1),
]
OUTER_X, WIDTH = 372, 109
LOWER_LID = [
    (401, 482, 1), (409.5, 491, 3), (421, 498.6, 4), (434, 502.8, 4.6), (446, 502.4, 4.1), (457, 499, 3.3),
    (465.5, 494.6, 2.3), (472, 490.5, 1),
]
UPPER_LID = [
    (388, 464), (395, 451), (407, 443.5), (422, 441), (437, 444.5), (449, 452), (458, 462), (461, 471), (448, 466),
    (432, 463), (410, 465),
]
FIXED_LID_POINTS = (0, *range(7, len(UPPER_LID)))   # those at the lashes; they go down with them all the way
WHITE_FROM_X, WHITE_TO_X = 396.5, 477
PUPIL = (435.5, 477.6)
IRIS_RADIUS = 12.6
CHEEK_LIFT = 7.5            # so far a smile pushes the lower lid up
CHEEK_FOLD = [(409, 507, 1), (428, 513, 2.6), (450, 512, 1)]

SHUT_LINE = [
    (372.5, 465, 1.2), (380, 475, 5.5), (392, 485.5, 8), (408, 493.5, 9.4), (425, 497.5, 9.8), (441, 497, 9),
    (456, 492.5, 7.5), (470, 486.5, 5), (481, 482, 1.2),
]
SHUT_LID = [(476, 481), (466, 463), (452, 451), (436, 444), (420, 442.5), (404, 446), (391, 455), (382, 468)]
SHUT_FOLD = [(472, 471, 1), (456, 454, 2), (436, 446.5, 2.6), (414, 447, 2.2), (394, 456, 1)]
SHUT_LASHES = [(383, 478.5, -9, 5), (392.5, 486, -8, 9), (404, 492, -6, 11), (417, 496.5, -3, 12)]     # x, y, how far


def draw_eyes(state: str, gaze: Gaze) -> Layer:
    """Both eyes: open, half, shut, happy, stern, sad, lazy or wink."""
    eyes = Layer()
    for side, own_state in zip(SIDES, states_of_both_eyes(state)):
        if own_state == "shut":
            _paint_shut_eye(eyes, PLACINGS[side])
        else:
            _paint_open_eye(eyes, side, own_state, gaze)
    return eyes


def _paint_shut_eye(eyes: Layer, place: Placing) -> None:
    """The upper lid comes down to the lower lashes."""
    line = [point[:2] for point in SHUT_LINE[1:]]
    eyes.area(joined(curve(place(line)), curve(place(SHUT_LID))), EYELID + 30, 0.5)
    eyes.line(place(SHUT_FOLD), EYELID - 30, 0.5)
    for x, y, right, down in SHUT_LASHES:
        eyes.line(place([(x, y, 5), (x + right * 0.5, y + down * 0.62, 3.2), (x + right, y + down, 1)]), BLACK)
    eyes.line(place(SHUT_LINE), BLACK)


def _lid_drop(state: str, inward: np.ndarray) -> np.ndarray:
    """How far her upper lid is down. inward: 0 at the outer corner of her eye, 1 at the inner one."""
    drops = {
        "open": 0, "happy": 0, "half": 8.5, "lazy": 5, "stern": 9 * (inward - 0.42), "sad": 8 * (0.5 - inward) + 2,
    }
    return drops[state] + 0 * inward


def _paint_open_eye(eyes: Layer, side: int, state: str, gaze: Gaze) -> None:
    """An eye that can see something."""
    place = PLACINGS[side]
    lashes, lower, lid = (np.array(points, float) for points in (LASHES, LOWER_LID, UPPER_LID))
    drop = _lid_drop(state, ((lashes[:, 0] - OUTER_X) / WIDTH).clip(0, 1))
    lashes[:, 1] += drop
    is_fixed = np.isin(np.arange(len(lid)), FIXED_LID_POINTS)
    lid[:, 1] += np.where(is_fixed, 1.05, 0.6) * np.interp(lid[:, 0], lashes[:, 0], drop)

    cheek_lift = CHEEK_LIFT if state == "happy" else 0
    upper_edge = curve(lashes[:, :2])
    begins_x = WHITE_FROM_X + max(0, -drop[2]) * 1.6
    is_free = (upper_edge[:, 0] > begins_x) & (upper_edge[:, 0] < WHITE_TO_X)
    white = joined(upper_edge[is_free], curve(lower[:, :2] - (0, cheek_lift))[::-1])
    inside = mask_of(place(white))
    eyes.fill(inside, EYE_WHITE)
    _paint_iris(eyes, side, gaze, inside)
    eyes.area(curve(place(lid), closed=True, corners=(0, 7)), EYELID, 0.6)
    if cheek_lift:
        lower *= (1, 1, 1.3)
        lower[:, 1] -= cheek_lift
        eyes.line(place(CHEEK_FOLD), SKIN_SHADE - 24, 0.5)
    eyes.line(place(lashes), BLACK)
    wing_y = lashes[1, 1]
    eyes.line(place([(384, wing_y + 1.6, 5), (376, wing_y - 2.5, 3.6), (368.5, wing_y - 9, 1)]), BLACK)
    eyes.line(place(lower), BLACK)


def _paint_iris(eyes: Layer, side: int, gaze: Gaze, inside: np.ndarray) -> None:
    """Where she looks. inside: a mask of what can be seen of her eye."""
    place, toward_right = PLACINGS[side], -1 if side == RIGHT else 1
    x, y = PUPIL[0] + toward_right * gaze[0], PUPIL[1] + gaze[1]
    eyes.area(place(ellipse(x, y, IRIS_RADIUS, IRIS_RADIUS)), INK, 0, inside)
    eyes.area(place(ellipse(x, y + 0.6, IRIS_RADIUS - 3.4, IRIS_RADIUS - 3.6)), IRIS, 0.7, inside)
    eyes.area(place(ellipse(x, y - 0.5, 5, 5)), INK + 8, 0.7, inside)
    eyes.area(place(ellipse(x - toward_right * 4.4, y - 1.6, 2.1, 1.9)), GLINT, 0.4, inside)
