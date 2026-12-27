# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""What the mouths of the police robot and of the soldier have in common: the sinking jaw, teeth, tongue, lip lines."""
from __future__ import annotations

from collections.abc import Sequence
from dataclasses import dataclass
from typing import NamedTuple

import numpy as np
from numpy.typing import ArrayLike

from .drawn_face import Point
from .layer import BLACK, Layer
from .shapes import ellipse, joined, oval

INK = 10
TEETH = 246
TONGUE_AT_TEETH = ("l", "th", "n")      # sounds that are made with the tongue at the upper teeth
LEAST_TEETH = 6                         # so much of them is always seen
TEETH_LEFT_RIGHT = 90                   # wider than any opening, which cuts them off

JAW_TOP, JAW_HEIGHT = 655, 90           # above this y nothing sinks; so much further down all does
JAW_SHARE = 0.36                        # his chin sinks by this share of what the lower lip does

ROUND_POINTS = 120
ROUND_LINE_WIDTH = 5.5


class Mouth(NamedTuple):
    """A mouth, compared with the closed one."""

    width: float            # half its width; for the soldier where its right corner is
    rise: float             # how far the upper lip goes up
    drop: float             # and the lower one down
    teeth: float = 0        # how much of the opening they fill; at 1 both rows are seen
    tongue: float = 0


@dataclass(frozen=True)
class Opening:
    """An open mouth, as it is drawn."""

    outline: np.ndarray
    middle_x: float
    half_width: float
    line_y: float                           # where the lips meet when it's closed
    mouth: Mouth
    upper_edge: np.ndarray | None = None    # from the left to the right; None if it's round
    lower_edge: np.ndarray | None = None

    @property
    def height(self) -> float:
        """How far the lips are apart."""
        return self.mouth.rise + self.mouth.drop

    @property
    def teeth_height(self) -> float:
        """How far down the upper teeth are seen."""
        return max(LEAST_TEETH, self.height * self.mouth.teeth)


def sunk_with_jaw(points: ArrayLike, sink: float) -> np.ndarray:
    """The points moved with his jaw: not at all at the height of his mouth, all the way at his chin."""
    result = np.array(points, float)
    share = ((result[:, 1] - JAW_TOP) / JAW_HEIGHT).clip(0, 1)
    result[:, 1] += sink * share * share * (3 - 2 * share)
    return result


def round_outline(name: str, x: float, y: float, half_width: float, half_height: float) -> np.ndarray:
    """The outline of a round opening, from its top on; the one for "ch" is nearly a rectangle."""
    return oval(x, y, half_width, half_height, power=0.7 if name == "ch" else 0.92, points=ROUND_POINTS,
                start_rad=-np.pi / 2)


# ---------------------------------------------------------------- what is seen in the opening

def paint_tongue(layer: Layer, opening: Opening, inside: np.ndarray, tone: float, width_share: float) -> None:
    """The tongue at the bottom of the mouth. inside: a mask of the opening."""
    amount = opening.mouth.tongue
    y = opening.line_y + opening.mouth.drop + 6 - opening.height * 0.1 * amount
    radii = opening.half_width * width_share, opening.height * 0.34 * amount + 4
    layer.area(ellipse(opening.middle_x, y, *radii), tone, 0.6, inside)


def paint_tongue_at_teeth(layer: Layer, opening: Opening, inside: np.ndarray, name: str, tone: float,
                          width_share: float) -> None:
    """The tongue at the upper teeth, for the sounds of TONGUE_AT_TEETH."""
    y = opening.line_y - opening.mouth.rise + opening.height * (0.62 if name == "l" else 0.72)
    layer.area(ellipse(opening.middle_x, y, opening.half_width * width_share, opening.height * 0.3), tone, 0.5, inside)


def paint_teeth(layer: Layer, opening: Opening, inside: np.ndarray, round_top_y: float) -> None:
    """The band of the teeth under the upper lip. round_top_y: where it begins in a round mouth."""
    if opening.upper_edge is None:
        left, right = opening.middle_x - TEETH_LEFT_RIGHT, opening.middle_x + TEETH_LEFT_RIGHT
        top, bottom = round_top_y - 8, round_top_y + 2 + opening.height * opening.mouth.teeth
        band = [(left, top), (right, top), (right, bottom), (left, bottom)]
    else:
        band = joined(opening.upper_edge - (0, 2), (opening.upper_edge + (0, opening.teeth_height))[::-1])
    layer.area(band, TEETH, 0.2, inside)


def paint_tooth_gaps(layer: Layer, opening: Opening, inside: np.ndarray, tops: Sequence[Point], lean: float) -> None:
    """Thin lines between his big square teeth. tops: where they begin. lean: how far they go to the right."""
    reach = opening.teeth_height
    for x, y in tops:
        end = y + reach * (0.98 if opening.mouth.teeth < 1 else 1.1)
        layer.line([(x, y - 2, 1.6), (x, y + reach * 0.5, 1.6), (x + lean, end, 1.6)], INK + 95, 0.3, inside)


# ---------------------------------------------------------------- lines around it

def paint_round_line(layer: Layer, outline: np.ndarray) -> None:
    """The line around a round mouth, in two halves that overlap: a line mustn't cross itself."""
    for half in (outline[:66], np.concatenate([outline[54:], outline[:7]])):
        layer.line([(x, y, ROUND_LINE_WIDTH) for x, y in half[::4]], BLACK)


def brush_points(edge: np.ndarray) -> np.ndarray:
    """Every eighth point of the edge of a lip and its last one: enough for a brush line."""
    last = len(edge) - 1
    return edge[np.unique(np.append(np.arange(0, len(edge), 8), last))]
