# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Yes Man's eyes: open, half, shut, happy, stern, sad, lazy, wink. His pupils are tall, with a slice cut out.

The eyes and what is in them have the same size in every state; lids and cheeks cover more or less of them.
"""
from __future__ import annotations

import functools
from typing import NamedTuple

import numpy as np
from numpy.typing import ArrayLike

from ...acting.vocabulary import Gaze
from ..drawn_face import LEFT, SIDES, states_of_both_eyes
from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, joined, mirrored, with_widths
from .lines import EYELID, INK, INK_FINE, MIDDLE_X

EYE_MIDDLE = (417, 386)         # of the left one; the other is its mirror image
# How far the outer and the inner edge of the line around it are from the middle in every direction, as the sum of
# waves: the share of the cosine and of the sine that goes around no times, once, twice ... (fitted to the original)
OUTER_EDGE_WAVES = [(102.07, 0), (-0.25, -0.26), (-18.98, -11.37), (0, 0), (1.64, 2.98), (0, 0), (0.06, -0.56)]
INNER_EDGE_WAVES = [
    (91.45, 0), (-0.88, 1.9), (-19.04, -11.3), (0.38, -0.27), (1.93, 3.51), (-0.11, 0.02), (0.03, -0.79),
]
EDGE_POINTS = 240
MEAN_WIDTH = 10.6               # of that line
SWELL = 1.45                    # how much more than in the original it swells and thins out
LEAST_WIDTH, MOST_WIDTH = 6.5, 17

PUPIL_RADII = (26.5, 44)


class _Pupil(NamedTuple):
    """The drawing of a pupil."""

    middle: tuple[float, float]
    lean_deg: float
    slice: list[tuple[float, float]]    # the piece that is cut out of it, from its middle


PUPILS = (
    _Pupil((416, 420), 8, [(1, -10), (-22, -36), (-46, -19)]),
    _Pupil((600, 420), -8, [(-3, -9.5), (-33, -34), (-42, -8)]),
)


class _Lid(NamedTuple):
    """How low an upper lid is at its outer end, in the middle and at its inner end; how much lower he looks."""

    outer_y: float
    middle_y: float
    inner_y: float
    looks_down: float


LIDS = {
    "half": _Lid(398, 410, 402, 6),
    "lazy": _Lid(378, 385, 380, 4),
    "stern": _Lid(330, 372, 428, 8),
    "sad": _Lid(404, 366, 336, 4),
    "shut": _Lid(450, 481, 456, 0),
}
CHEEK = [(318, 500), (352, 470), (410, 448), (474, 452), (520, 474)]    # pushes the lower lid up when he is happy
HAPPY_LOOKS_DOWN = -10


class _EyeEdges(NamedTuple):
    """The outer and the inner edge of the line around his left eye, and the line between them."""

    outer: np.ndarray
    inner: np.ndarray
    middle: np.ndarray


@functools.lru_cache(1)
def _eye_edges() -> _EyeEdges:
    """The edges of the left eye."""
    angle = np.linspace(-np.pi, np.pi, EDGE_POINTS, endpoint=False)
    outer, inner = (_sum_of_waves(waves, angle) for waves in (OUTER_EDGE_WAVES, INNER_EDGE_WAVES))
    middle = (outer + inner) / 2
    width = (MEAN_WIDTH + SWELL * (outer - inner - MEAN_WIDTH)).clip(LEAST_WIDTH, MOST_WIDTH)
    direction = np.stack([np.cos(angle), np.sin(angle)], 1)
    distances = (middle + width / 2, middle - width / 2, middle)
    return _EyeEdges(*(np.array(EYE_MIDDLE) + direction * distance[:, None] for distance in distances))


def _sum_of_waves(waves: list[tuple[float, float]], angle: np.ndarray) -> np.ndarray:
    """How far an edge is from the middle of the eye at each angle."""
    return sum(
        cosine * np.cos(times * (angle + np.pi)) + sine * np.sin(times * (angle + np.pi))
        for times, (cosine, sine) in enumerate(waves)
    )


def draw_eyes(state: str, gaze: Gaze = (0, 0)) -> Layer:
    """Both eyes. gaze: how far his pupils are moved to the right and down."""
    layer = Layer()
    for side, how in zip(SIDES, states_of_both_eyes(state)):
        _paint_eye(layer, side, how, gaze)
    return layer


def _on_side(points: ArrayLike, side: int) -> np.ndarray:
    """Points of the left eye, or the same for the right one."""
    return np.array(points, float) if side == LEFT else mirrored(points, MIDDLE_X)


def _paint_eye(layer: Layer, side: int, state: str, gaze: Gaze) -> None:
    """One eye with all that is in it."""
    edges = _eye_edges()
    inside = mask_of(_on_side(edges.middle, side))
    is_seen, looks_down, line = inside, 0, None
    if state in LIDS:
        looks_down = LIDS[state].looks_down
        line = curve(_on_side(_lid_line(state), side))
        below = mask_of(joined(line, [(line[-1, 0], 560), (line[0, 0], 560)]))
        is_seen = inside * below
        layer.fill(inside if state == "shut" else inside * (1 - below), EYELID)
    elif state == "happy":
        looks_down = HAPPY_LOOKS_DOWN
        line = curve(_on_side(CHEEK, side))
        above = mask_of(joined(line, [(line[-1, 0], 200), (line[0, 0], 200)]))
        is_seen = inside * above
        layer.fill(inside * (1 - above), EYELID)
    if state != "shut":
        pupil = PUPILS[side]
        x, y = pupil.middle[0] + gaze[0], pupil.middle[1] + gaze[1] + looks_down
        shape = mask_of(ellipse(x, y, *PUPIL_RADII, pupil.lean_deg)) * (1 - mask_of(np.array(pupil.slice) + (x, y)))
        layer.fill(shape * is_seen, INK)
    if line is not None:
        middle_width = {"shut": 14, "happy": 11}.get(state, 12)
        widths = [middle_width - 4, middle_width - 1, middle_width, middle_width - 1, middle_width - 4]
        layer.line(with_widths(line[::8], [0, 0.25, 0.5, 0.75, 1], widths), INK, 0, inside)
    if state in ("shut", "half"):       # the crease above the lid
        y = LIDS[state].middle_y
        crease = curve(_on_side([(372, y - 62, 1), (398, y - 71, 4.5), (430, y - 72, 4.5), (458, y - 64, 1)], side))
        layer.line(crease[::8], INK_FINE, 0.3, inside)
    layer.fill(mask_of(_on_side(edges.outer, side)) * (1 - mask_of(_on_side(edges.inner, side))), INK)


def _lid_line(state: str) -> list[tuple[float, float]]:
    """The lower edge of the left lid, on both sides a little longer than the eye is wide."""
    lid = LIDS[state]
    beyond_inner = lid.inner_y + (12 if state == "stern" else -8)
    return [(300, lid.outer_y - 8), (345, lid.outer_y), (417, lid.middle_y), (489, lid.inner_y), (534, beyond_inner)]
