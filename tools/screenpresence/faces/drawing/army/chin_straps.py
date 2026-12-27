# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The soldier's chin straps. The plugin turns each around its hook on the helmet, so that they swing.

A strap is folded around the lower bar of a metal loop, which hangs from the helmet.
"""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ..drawn_face import Point
from ..layer import Layer, mask_of
from ..shapes import Points, between, curve, even_stroke, joined, stroke
from .tones import STRAP, WIRE, WIRE_LIGHT, WIRE_SHADE

WIRE_LINE_WIDTH, WIRE_WIDTH = 13, 7     # with its ink lines on both sides, and without
STRAP_LINE_WIDTH = 5.5


class _StrapShape(NamedTuple):
    """The drawing of a strap."""

    hook: Point
    left: Points            # its left edge from the fold down
    end: Points
    right: Points           # its right edge up to the fold
    fold: Points
    loop: Points            # the corners of the wire: down, across, up
    seam: Points            # where its end is sewn down, as a brush line


LEFT_STRAP = _StrapShape(
    hook=(304, 463),
    left=[
        (290.5, 508), (291, 522), (289.5, 541), (285.5, 562), (280, 588), (274, 618), (268, 648), (263.5, 672),
        (260, 688),
    ],
    end=[(276, 694.5), (288, 691)],
    right=[(292.5, 665), (298, 639), (304, 610), (310, 580), (315, 553), (317, 530), (316.5, 512)],
    fold=[(314.5, 503.5), (304, 501), (293, 502.5)],
    loop=[(287, 466), (285.5, 508), (329, 512), (330, 470)],
    seam=[(294, 519, 1.2), (304, 520.5, 2.6), (313.5, 521.5, 1.2)],
)
# a little shorter than in the original, or it would run off the robot's screen
RIGHT_STRAP = _StrapShape(
    hook=(744, 480),
    left=[
        (731, 531), (732, 548), (732, 570), (731, 594), (730.5, 635), (731.5, 676), (736, 714), (741, 754),
        (747, 793), (752, 814),
    ],
    end=[(757, 828), (765, 836), (774, 838), (783, 833), (787.5, 822)],
    right=[
        (784, 804), (777, 781), (770, 749), (765.5, 714), (761.5, 681), (758.5, 645), (758, 605), (759, 575),
        (759.5, 548),
    ],
    fold=[(757, 536), (745, 527), (734, 523.5)],
    loop=[(727, 474), (725.5, 528), (764, 546), (764, 490)],
    seam=[(735, 546, 1.2), (745, 550, 2.6), (756, 555.5, 1.2)],
)


class ChinStrap(NamedTuple):
    """A strap, and the point on the helmet that it hangs from."""

    layer: Layer
    hook: Point


def draw_chin_straps() -> tuple[ChinStrap, ChinStrap]:
    """The left one, which is behind his head, and the right one in front of it."""
    return _draw_strap(LEFT_STRAP), _draw_strap(RIGHT_STRAP)


def _draw_strap(shape: _StrapShape) -> ChinStrap:
    """One strap with its loop, hanging straight down."""
    layer = Layer()
    _paint_loop(layer, shape.loop)
    line = joined(shape.left, shape.end, shape.right, shape.fold)
    outline = curve(line, closed=True)
    layer.area(outline, STRAP)
    inside = mask_of(outline)
    # darker towards its end, and lighter above, where it is folded and so twice as thick
    low = max(y for _, y in line)
    layer.area([(200, low - 70), (840, low - 70), (840, low + 20), (200, low + 20)], STRAP - 26, 22, inside)
    seam = curve(shape.seam)[:, :2]
    layer.area(joined(seam + (0, 1), seam[::-1] + (0, 9)), STRAP - 22, 2.5, inside)
    # The line around it starts between two points and not in a corner, or that would stay open. A short stroke closes
    # it, as a line mustn't cross itself.
    before, after = line[3], line[4]
    start = np.mean([before, after], 0)
    layer.line(even_stroke([start, *line[4:], *line[:4], start], STRAP_LINE_WIDTH))
    layer.line(even_stroke([between(start, before, 0.7), start, between(start, after, 0.7)], STRAP_LINE_WIDTH))
    return ChinStrap(layer.line(shape.seam), shape.hook)


def _paint_loop(layer: Layer, corners: Points) -> None:
    """The wire with an ink line on both sides, a shade below and a light above."""
    wire = _wire_line(corners)
    layer.line(even_stroke(wire, WIRE_LINE_WIDTH))
    layer.line(even_stroke(wire, WIRE_WIDTH), WIRE)
    inside = mask_of(stroke(even_stroke(wire, WIRE_WIDTH)))
    layer.line(even_stroke(wire + (1.6, 1.4), 2.6), WIRE_SHADE, 0.5, inside)
    layer.line(even_stroke(wire + (-1.4, -1.2), 2.2), WIRE_LIGHT, 0.4, inside)


def _wire_line(corners: Points) -> np.ndarray:
    """The middle of the wire. It is bent at its two lower corners."""
    top_left, left, right, top_right = np.array(corners, float)
    above_left, beside_left = left + (left - top_left) * -0.12, left + (right - left) * 0.14
    beside_right, above_right = right + (left - right) * 0.14, right + (top_right - right) * 0.12
    wire = joined(
        curve([top_left, between(top_left, left, 0.5), above_left]),
        curve([above_left, left + (right - left) * 0.05 + (0, -1.2), beside_left]),
        curve([beside_left, beside_right]),
        curve([beside_right, right + (left - right) * 0.05 + (0, -1.2), above_right]),
        curve([above_right, top_right]),
    )
    is_apart = np.append(True, np.hypot(*np.diff(wire, axis=0).T) > 0.2)    # not the points where two pieces meet
    return wire[is_apart][::4]
