# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Lines and outlines as lists of points, before anything is painted (layer.py does that).

A point is (x, y) in a picture of 1024x1024; a point of a brush line has the brush's width there as a third number.
Every function takes lists or arrays of points and returns a new array of floats, one point per row.

Lines are drawn as brush strokes that thin out towards their ends, because the game's own pictures are drawn that way:
a line of even width with blunt ends is noticed at once as something that was added.
"""
from __future__ import annotations

from collections.abc import Sequence

import numpy as np
from numpy.typing import ArrayLike

Points = list[tuple[float, ...]]        # a line or an outline as it is written in a drawing: (x, y) or (x, y, width)

MIN_WIDTH = 0.6             # a thinner line would break up into dots
MIN_POINTS_PER_PIECE = 3
CAP_POINTS = 12             # of the half circle at the end of a stroke
ELLIPSE_POINTS = 80


def curve(points: ArrayLike, closed: bool = False, corners: Sequence[int] = ()) -> np.ndarray:
    """A smooth line through the points, about one point per picture point.

    It turns sharply only at the corners, given as positions in the list. A width in the third column runs smoothly too.
    """
    given = np.array(points, float)
    count = len(given)
    pieces = []
    for i in range(count if closed else count - 1):
        start, end = given[i], given[(i + 1) % count]
        before = given[i - 1] if (closed or i > 0) and i not in corners else start
        after = given[(i + 2) % count] if (closed or i + 2 < count) and (i + 1) % count not in corners else end
        steps = max(MIN_POINTS_PER_PIECE, int(np.hypot(*(end - start)[:2])))
        t = np.linspace(0, 1, steps, endpoint=False)[:, None]
        # a Catmull-Rom spline: at every point it runs parallel to the line between its neighbours
        pieces.append(0.5 * (2 * start + (end - before) * t
                             + (2 * before - 5 * start + 4 * end - after) * t ** 2
                             + (3 * start - before - 3 * end + after) * t ** 3))
    if not closed:
        pieces.append(given[-1:])
    return np.concatenate(pieces)


def stroke(points: ArrayLike, corners: Sequence[int] = ()) -> np.ndarray:
    """The outline of a brush line through (x, y, width), with round ends."""
    line = curve(points, corners=corners)
    along = np.gradient(line[:, :2], axis=0)
    along /= np.hypot(along[:, 0], along[:, 1])[:, None] + 1e-9
    radius = np.maximum(line[:, 2:3], MIN_WIDTH) / 2
    side = np.stack([-along[:, 1], along[:, 0]], 1) * radius
    return np.concatenate([
        line[:, :2] + side,
        _cap(line[-1, :2], along[-1], radius[-1]),
        (line[:, :2] - side)[::-1],
        _cap(line[0, :2], -along[0], radius[0]),
    ])


def _cap(end: np.ndarray, along: np.ndarray, radius: np.ndarray) -> np.ndarray:
    """The half circle around the end of a stroke that runs in the direction `along`."""
    angle = np.linspace(-np.pi / 2, np.pi / 2, CAP_POINTS)[1:-1]
    across = np.array([-along[1], along[0]])
    return end + radius * (np.cos(angle)[:, None] * along - np.sin(angle)[:, None] * across)


def ellipse(x: float, y: float, radius_x: float, radius_y: float, turn_deg: float = 0) -> np.ndarray:
    """The outline of an ellipse around (x, y), turned by so many degrees."""
    angle = np.linspace(0, 2 * np.pi, ELLIPSE_POINTS, endpoint=False)
    cos, sin = np.cos(np.radians(turn_deg)), np.sin(np.radians(turn_deg))
    return np.stack([
        x + radius_x * np.cos(angle) * cos - radius_y * np.sin(angle) * sin,
        y + radius_x * np.cos(angle) * sin + radius_y * np.sin(angle) * cos,
    ], 1)


def oval(x: float, y: float, radius_x: float, radius_y: float, *, power: float = 1, points: int = 120,
         start_rad: float = 0) -> np.ndarray:
    """The outline of a round mouth: an ellipse if `power` is 1, more like a rectangle the smaller that is.

    start_rad: the angle of its first point; 0 is on the right, and it goes on downwards.
    """
    angle = np.linspace(0, 2 * np.pi, points, endpoint=False) + start_rad
    return np.stack([
        x + np.sign(np.cos(angle)) * np.abs(np.cos(angle)) ** power * radius_x,
        y + np.sign(np.sin(angle)) * np.abs(np.sin(angle)) ** power * radius_y,
    ], 1)


def moved(points: ArrayLike, dx: float = 0, dy: float = 0, turn_deg: float = 0,
          about: Sequence[float] = (0, 0)) -> np.ndarray:
    """The points turned around `about`, clockwise on the screen, and then moved. Widths stay as they are."""
    result = np.asarray(points, float).copy()
    cos, sin = np.cos(np.radians(turn_deg)), np.sin(np.radians(turn_deg))
    away = result[:, :2] - about
    turned = np.stack([away[:, 0] * cos - away[:, 1] * sin, away[:, 0] * sin + away[:, 1] * cos], 1)
    result[:, :2] = turned + about + (dx, dy)
    return result


def turned_point(point: Sequence[float], dx: float = 0, dy: float = 0, turn_deg: float = 0,
                 about: Sequence[float] = (0, 0)) -> np.ndarray:
    """Where one point goes; see moved."""
    return moved([point], dx, dy, turn_deg, about)[0]


def mirrored(points: ArrayLike, axis_x: float) -> np.ndarray:
    """The points on the other side of the upright line x = axis_x."""
    result = np.array(points, float)
    result[:, 0] = 2 * axis_x - result[:, 0]
    return result


def between(first: ArrayLike, second: ArrayLike, share: float) -> np.ndarray:
    """What lies between two points or two lines: the first at share 0, the second at 1."""
    return np.array(first, float) * (1 - share) + np.array(second, float) * share


def joined(*parts: ArrayLike) -> np.ndarray:
    """One outline from pieces that follow each other. Widths are left out."""
    return np.concatenate([np.asarray(part, float)[:, :2] for part in parts])


def smooth_outline(*lines: ArrayLike) -> np.ndarray:
    """One outline from lines that meet: it is smooth along each of them, and has a corner where two of them meet."""
    return joined(*(curve(line) for line in lines))


# ---------------------------------------------------------------- the widths of a brush line

def with_widths(points: ArrayLike, shares: Sequence[float], widths: Sequence[float]) -> np.ndarray:
    """A brush line with these widths at these shares of its points (0: its first one, 1: its last one)."""
    line = np.asarray(points, float)[:, :2]
    return np.column_stack([line, np.interp(np.linspace(0, 1, len(line)), shares, widths)])


def even_stroke(points: ArrayLike, width: float, ends: tuple[float, float] = (1, 1)) -> np.ndarray:
    """A brush line of even width. ends: how wide it is at its first and its last point, as a share of the width."""
    line = np.asarray(points, float)[:, :2]
    share = np.interp(np.linspace(0, 1, len(line)), [0, 0.12, 0.88, 1], [ends[0], 1, 1, ends[1]])
    return np.column_stack([line, width * share])


def closed_stroke(outline: ArrayLike, width: float, every: int) -> np.ndarray:
    """A brush line of even width all around an outline, through every so many of its points."""
    points = np.asarray(outline, float)
    return even_stroke(np.concatenate([points[::every], points[:1]]), width)
