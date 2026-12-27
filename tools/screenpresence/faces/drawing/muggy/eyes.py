# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Muggy's large eyes: open, half, shut, happy, stern, sad, lazy, wink.

They have the same size in every state; lids and cheeks cover more or less of them. The line around them is heavy above
and thin below, as in the original.
"""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ...acting.vocabulary import Gaze
from ..drawn_face import LEFT, SIDES, states_of_both_eyes
from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, joined, with_widths
from .tones import EYE_WHITE, EYELID, INK

LEAN = np.tan(np.radians(10))   # the eyes sit on a cup that leans, and so do their lids
WHOLE_GLINT = 0.93              # the light in his pupil is only drawn if so much of it is seen: no slivers under a lid
OUTLINE_POINTS = 72


class _Eye(NamedTuple):
    """The place, the size and the look of one eye."""

    x: float
    y: float
    radius_x: float
    radius_y: float
    pupil_radii: tuple[float, float]
    lid_tone: float
    heavy_side_rad: float       # how far from the top the line around it is heaviest


EYES = (
    _Eye(496.5, 518, 63.5, 69, (37, 41), EYELID, 0.35),
    _Eye(668, 557, 52.5, 56.5, (33, 37), EYELID - 14, 0.35 * 0.5),      # further away
)


class _Lid(NamedTuple):
    """How low an upper lid hangs, in parts of half the eye's height below its middle; how much lower he looks."""

    outer: float
    middle: float
    inner: float
    looks_down: float


LIDS = {
    "half": _Lid(-0.12, -0.02, -0.12, 9),
    "lazy": _Lid(-0.3, -0.24, -0.3, 6),
    "stern": _Lid(-0.62, -0.32, 0.1, 6),
    "sad": _Lid(0.02, -0.4, -0.72, 4),
    "shut": _Lid(0.4, 0.66, 0.4, 0),
}
LID_X = np.array([-1.25, -0.9, 0, 0.9, 1.25])       # in parts of half the eye's width
CHEEK_X = np.array([-1.2, -0.7, 0, 0.7, 1.2])       # the cheek pushes the lower lid up when he is happy
CHEEK_Y = np.array([0.78, 0.55, 0.42, 0.55, 0.78])
HAPPY_LOOKS_DOWN = -8


def draw_eyes(state: str, gaze: Gaze = (0, 0)) -> Layer:
    """Both eyes. gaze: how far his pupils are moved to the right and down."""
    layer = Layer()
    for side, how in zip(SIDES, states_of_both_eyes(state)):
        _paint_eye(layer, side, how, gaze)
    return layer


def _paint_eye(layer: Layer, side: int, state: str, gaze: Gaze) -> None:
    """One eye with all that is in it."""
    eye = EYES[side]
    inside = mask_of(ellipse(eye.x, eye.y, eye.radius_x, eye.radius_y))
    layer.fill(inside, EYE_WHITE)
    is_seen, looks_down, line = inside, 0, None
    if state in LIDS:
        looks_down = LIDS[state].looks_down
        line = _on_eye(eye, LID_X, _lid_heights(state, side))
        low_y = eye.y + 2 * eye.radius_y
        is_seen = inside * mask_of(joined(line, [(line[-1, 0], low_y), (line[0, 0], low_y)]))
    elif state == "happy":
        looks_down = HAPPY_LOOKS_DOWN
        line = _on_eye(eye, CHEEK_X, CHEEK_Y)
        high_y = eye.y - 2 * eye.radius_y
        is_seen = inside * mask_of(joined(line, [(line[-1, 0], high_y), (line[0, 0], high_y)]))
    if state != "shut":
        _paint_pupil(layer, eye, gaze, looks_down, is_seen)
    if line is not None:
        layer.fill(inside if state == "shut" else inside * (1 - is_seen), eye.lid_tone)
        width = 11 if state == "shut" else 9
        widths = [width - 3, width, width + 1, width, width - 3]
        layer.line(with_widths(line[::6], [0, 0.2, 0.5, 0.8, 1], widths), INK, 0, inside)
    layer.fill(_line_around(eye), INK)


def _lid_heights(state: str, side: int) -> np.ndarray:
    """How low the lid is at each of LID_X, from the left to the right."""
    lid = LIDS[state]
    beyond_inner = lid.inner + (0.1 if state == "stern" else -0.06)
    heights = np.array([lid.outer - 0.06, lid.outer, lid.middle, lid.inner, beyond_inner])
    return heights if side == LEFT else heights[::-1]


def _on_eye(eye: _Eye, across: np.ndarray, down: np.ndarray) -> np.ndarray:
    """A line across an eye, given in parts of its half width and half height."""
    x = eye.x + across * eye.radius_x
    y = eye.y + down * eye.radius_y + across * eye.radius_x * LEAN
    return curve(np.column_stack([x, y]))


def _paint_pupil(layer: Layer, eye: _Eye, gaze: Gaze, looks_down: float, is_seen: np.ndarray) -> None:
    """The pupil with a light in it, where the lid leaves it free."""
    size = eye.radius_x / EYES[LEFT].radius_x
    x, y = eye.x + gaze[0] * size, eye.y + (gaze[1] + looks_down) * size
    layer.area(ellipse(x, y, *eye.pupil_radii), INK, 0, is_seen)
    glint = mask_of(ellipse(x - 10 * size, y - 13 * size, 8 * size, 9.5 * size))
    if (glint * is_seen).sum() > WHOLE_GLINT * glint.sum():
        layer.fill(glint, EYE_WHITE)


def _line_around(eye: _Eye) -> np.ndarray:
    """A mask of the line around an eye."""
    angle = np.linspace(0, 2 * np.pi, OUTLINE_POINTS, endpoint=False)
    width = 3.2 + 8.3 * np.clip(0.35 - np.sin(angle - eye.heavy_side_rad), 0, 1.2) / 1.2

    def edge(outward: int) -> np.ndarray:
        """The outer (1) or the inner (-1) edge of the line, as a mask."""
        x = eye.x + (eye.radius_x + outward * width / 2) * np.cos(angle)
        y = eye.y + (eye.radius_y + outward * width / 2) * np.sin(angle)
        return mask_of(curve(np.column_stack([x, y]), closed=True))

    return np.maximum(edge(1) - edge(-1), 0)
