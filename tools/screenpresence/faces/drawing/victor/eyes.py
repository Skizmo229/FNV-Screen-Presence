# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Victor's eyes: open, half, shut, happy, stern, sad, lazy, wink.

Eyes and pupils have the same size in every state: when they grew with a mood, it was noticed at once. A lid that comes
down, or a cheek that comes up, covers more or less of them instead.
"""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ...acting.vocabulary import Gaze
from ..drawn_face import states_of_both_eyes
from ..layer import BLACK, Layer, mask_of
from ..shapes import Points, curve, ellipse, joined
from .tones import EYE_WHITE, SKIN_DARK, SKIN_LIGHT

GLINT = 78                      # the light in his pupil
GLINT_AT = (-2.4, -2.6)
GLINT_RADII = (2.0, 1.8)
LOOKS_DOWN = {"half": 6.5, "happy": -3, "stern": 2.5, "sad": 1, "lazy": 2.5}    # so that his pupil stays in sight


class _Eye(NamedTuple):
    """The drawings of one eye. Lines are (x, y, width)."""

    outline: Points                 # the line around it when it's open
    white: np.ndarray
    pupil: tuple[float, float]
    pupil_radius: float
    gaze_share: float               # the far eye moves less to the side
    skin: float                     # the tone of the lids
    shut: tuple[Points, Points]     # the line of the shut eye, and the crease above it
    # when he's happy his cheek pushes the lower lid up
    cheek_line: Points
    cheek_room: np.ndarray          # where the cheek may cover the eye
    # an upper lid that comes down
    lid_room: np.ndarray
    lid_top: Points                 # closes the area of the lid above its line
    lid_widths: tuple[float, ...]
    lid_line_inset: tuple[float, float]     # its line is this much shorter than the lid at both ends


LEFT_WHITE = curve([
    (476, 412), (484, 400), (498, 395), (512, 399), (521, 411), (522, 424), (515, 435), (502, 440.5), (488, 438),
    (479, 428),
], closed=True)
RIGHT_WHITE = curve([
    (597, 414), (604, 407), (613, 405.5), (622, 409), (627, 418), (626, 430), (619, 439), (609, 441.5), (600, 438.5),
    (597, 428),
], closed=True)

LEFT_EYE = _Eye(
    outline=[
        (474, 417, 5), (475.5, 407, 6.3), (483.5, 397, 7), (497, 392.7, 7.5), (511, 395.5, 7), (520.5, 405, 6.5),
        (526, 416, 5),
    ],
    white=LEFT_WHITE,
    pupil=(499, 418.5),
    pupil_radius=8.4,
    gaze_share=1,
    skin=SKIN_DARK,
    shut=(
        [(474, 422, 4), (484, 430.5, 6.5), (499, 434.5, 7.5), (514, 431, 6.8), (526, 421.5, 4.5)],
        [(480, 409, 1.5), (497, 403.5, 3), (516, 408, 1.5)],
    ),
    cheek_line=[(471, 436, 3), (482, 428.5, 5.5), (497, 425.5, 6.5), (512, 427.5, 5.5), (525, 434, 3)],
    cheek_room=LEFT_WHITE * 1.06 - (29.94, 25.2),       # a little larger than the eye, around its middle
    lid_room=ellipse(499, 416, 27, 25),
    lid_top=[(531, 386), (469, 386)],
    lid_widths=(4.5, 6.8, 7.5, 6.8, 4.5),
    lid_line_inset=(3.5, 4),
)
RIGHT_EYE = _Eye(
    outline=[
        (597, 411.5, 5), (603, 405.8, 6), (613, 403.2, 7), (623, 406, 7), (629, 416, 6.6), (628.5, 426, 5),
        (625.5, 432, 3),
    ],
    white=RIGHT_WHITE,
    pupil=(607.5, 425),
    pupil_radius=7.6,
    gaze_share=0.8,
    skin=SKIN_LIGHT,
    shut=(
        [(600, 426, 4), (606, 432, 6), (615, 434, 6.8), (624, 430, 5.5), (630, 423, 3.5)],
        [(604, 413.5, 1.5), (613, 410, 2.8), (622, 413, 1.5)],
    ),
    cheek_line=[(596, 438, 3), (604, 432.5, 5), (614, 431, 6), (624, 433.5, 4.5), (630, 438, 2.5)],
    cheek_room=ellipse(612, 437, 17, 12),
    lid_room=ellipse(614, 420, 16, 18),
    lid_top=[(634, 400), (595, 400)],
    lid_widths=(4.5, 6.5, 6.8, 4.5),
    lid_line_inset=(3, 1),
)
EYES = (LEFT_EYE, RIGHT_EYE)


class _Lid(NamedTuple):
    """The lower edge of an upper lid, and the crease above it, if one is seen."""

    edge: Points
    crease: Points | None = None


LIDS = {        # of the left and of the right eye
    "half": (
        _Lid([(470, 419), (484, 420.5), (499, 422), (514, 421), (530, 417)],
             [(480, 405, 1.5), (497, 399, 3.2), (516, 404, 1.5)]),
        _Lid([(596, 419), (606, 424), (618, 424.5), (631, 419)],
             [(603, 410.5, 1.5), (613, 406.5, 3), (624, 410.5, 1.5)]),
    ),
    "lazy": (
        _Lid([(470, 411), (484, 410.5), (499, 411), (514, 411), (530, 411)],
             [(482, 399, 1.5), (498, 395, 3), (514, 398.5, 1.5)]),
        _Lid([(595, 415), (606, 416.5), (618, 416), (632, 413)],
             [(604, 405.5, 1.5), (613, 403, 2.6), (623, 405.5, 1.5)]),
    ),
    "stern": (
        _Lid([(469, 401), (484, 405), (499, 410.5), (514, 416.5), (531, 423.5)]),
        _Lid([(594, 423), (606, 418), (618, 412.5), (633, 406)]),
    ),
    "sad": (
        _Lid([(470, 419), (484, 413), (499, 407.5), (514, 403.5), (529, 402)]),
        _Lid([(595, 409.5), (606, 411.5), (618, 416), (631, 422.5)]),
    ),
}


def draw_eyes(state: str, gaze: Gaze = (0, 0)) -> Layer:
    """Both eyes. gaze: how far his pupils are moved to the right and down."""
    layer = Layer()
    for side, (eye, how) in enumerate(zip(EYES, states_of_both_eyes(state))):
        if how == "shut":
            layer.lines(eye.shut)
            continue
        _paint_eyeball(layer, eye, gaze[0] * eye.gaze_share, gaze[1] + LOOKS_DOWN.get(how, 0))
        if how in LIDS:
            _paint_lid(layer, eye, LIDS[how][side])
            continue
        layer.line(eye.outline)
        if how == "happy":
            _paint_cheek(layer, eye)
    return layer


def _paint_eyeball(layer: Layer, eye: _Eye, right: float, down: float) -> None:
    """The white and the pupil. right, down: how far the pupil is moved."""
    x, y = eye.pupil[0] + right, eye.pupil[1] + down
    inside = mask_of(eye.white)
    layer.fill(inside, EYE_WHITE)
    layer.area(ellipse(x, y, eye.pupil_radius, eye.pupil_radius), BLACK, 0, inside)
    layer.area(ellipse(x + GLINT_AT[0], y + GLINT_AT[1], *GLINT_RADII), GLINT, 0.3, inside)


def _paint_cheek(layer: Layer, eye: _Eye) -> None:
    """The cheek over the lower part of the eye, with its line."""
    (left, *_), (right, *_) = eye.cheek_line[0], eye.cheek_line[-1]
    cheek = joined(curve(eye.cheek_line), [(right + 4, 460), (left - 4, 460)])
    layer.area(cheek, eye.skin, 0, mask_of(eye.cheek_room))
    layer.line(eye.cheek_line)


def _paint_lid(layer: Layer, eye: _Eye, lid: _Lid) -> None:
    """The upper lid over the upper part of the eye, with its line."""
    layer.area(joined(curve(lid.edge), eye.lid_top), eye.skin, 0, mask_of(eye.lid_room))
    line = np.column_stack([lid.edge, eye.lid_widths])
    line[0, 0] += eye.lid_line_inset[0]
    line[-1, 0] -= eye.lid_line_inset[1]
    layer.line(line)
    if lid.crease:
        layer.line(lid.crease)
