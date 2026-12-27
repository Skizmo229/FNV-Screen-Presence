# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""A layer of a drawing: what the parts of a face are painted on, put on top of each other, bent and turned.

Points are in the picture of 1024x1024; the layer itself is twice as large in both directions and is made smaller at the
very end (reduced), which gives the lines their smooth edges.
"""
from __future__ import annotations

from collections.abc import Sequence

import numpy as np
from numpy.typing import ArrayLike
from PIL import Image, ImageDraw
from scipy import ndimage

from .shapes import stroke

PICTURE_SIZE = 1024
SCALE = 2                               # points of a layer for one of the picture
DRAWING_SIZE = PICTURE_SIZE * SCALE
OUTLINE_SCALE = 4                       # an outline is filled this much larger still, for its soft edge
BLACK = 1.5                             # the darkest tone of the game's own pictures; most lines have it

Region = tuple[slice, slice]


class Layer:
    """The tone and the cover of every point.

    cover: 0 where nothing is painted, 1 where nothing shines through. tone: the brightness (0 to 255) multiplied by
    the cover, so that layers can be put on top of each other without a dark or light rim.
    """

    def __init__(self, tone: np.ndarray | None = None, cover: np.ndarray | None = None) -> None:
        """An empty layer, or one with these two arrays."""
        self.tone = _nothing() if tone is None else tone
        self.cover = _nothing() if cover is None else cover

    @classmethod
    def filled(cls, brightness: float) -> Layer:
        """A layer that is covered with one tone everywhere."""
        size = (DRAWING_SIZE, DRAWING_SIZE)
        return cls(np.full(size, brightness, np.float32), np.ones(size, np.float32))

    def copy(self) -> Layer:
        """The same again, to be painted on."""
        return Layer(self.tone.copy(), self.cover.copy())

    # ------------------------------------------------------------ painting

    def fill(self, mask: np.ndarray, brightness: float | np.ndarray) -> Layer:
        """Paints where the mask is above 0; at 1 nothing of what was there is left. Returns the layer."""
        self._paint(np.s_[:, :], mask, brightness)
        return self

    def area(self, outline: ArrayLike, brightness: float, softness: float = 0, inside: np.ndarray | None = None,
             strength: float = 1.0) -> Layer:
        """Paints what is inside an outline. Returns the layer.

        softness: how far its edge is blurred, in picture points. inside: a mask; nothing is painted outside of it.
        strength: how much the paint covers.
        """
        corners = (np.asarray(outline)[:, :2] + 0.5) * SCALE
        margin = int(3 * softness * SCALE) + 3
        left, top = np.maximum(np.floor(corners.min(0)).astype(int) - margin, 0)
        right, bottom = np.minimum(np.ceil(corners.max(0)).astype(int) + margin, DRAWING_SIZE)
        if right <= left or bottom <= top:
            return self
        width, height = right - left, bottom - top
        large = Image.new("L", (width * OUTLINE_SCALE, height * OUTLINE_SCALE))
        ImageDraw.Draw(large).polygon([tuple(p) for p in (corners - (left, top)) * OUTLINE_SCALE], fill=255)
        mask = np.asarray(large.resize((width, height), Image.BOX), np.float32) / 255
        if softness:
            mask = ndimage.gaussian_filter(mask, softness * SCALE)
        region = np.s_[top:bottom, left:right]
        if inside is not None:
            mask = mask * inside[region]
        self._paint(region, mask * strength, brightness)
        return self

    def line(self, points: ArrayLike, brightness: float = BLACK, softness: float = 0,
             inside: np.ndarray | None = None, corners: Sequence[int] = (), strength: float = 1.0) -> Layer:
        """Paints a brush line through (x, y, width); see shapes.stroke and area. Returns the layer."""
        return self.area(stroke(points, corners), brightness, softness, inside, strength)

    def lines(self, several: Sequence[ArrayLike], brightness: float = BLACK, softness: float = 0,
              inside: np.ndarray | None = None) -> Layer:
        """Paints several brush lines, one after the other. Returns the layer."""
        for points in several:
            self.line(points, brightness, softness, inside)
        return self

    def _paint(self, region: Region, mask: np.ndarray, brightness: float | np.ndarray) -> None:
        """Mixes a tone into what is there."""
        self.tone[region] = self.tone[region] * (1 - mask) + brightness * mask
        self.cover[region] = self.cover[region] * (1 - mask) + mask

    def cut(self, mask: np.ndarray) -> None:
        """Takes away what is under the mask: what lies behind the layer is seen there again."""
        self.tone *= 1 - mask
        self.cover *= 1 - mask

    def only(self, mask: np.ndarray) -> Layer:
        """What of this layer is under the mask, as a new layer."""
        return Layer(self.tone * mask, self.cover * mask)

    def shaped(self, mask: np.ndarray) -> Layer:
        """A layer that is painted everywhere, cut to the shape of the mask."""
        return Layer(self.tone * mask, mask)

    # ------------------------------------------------------------ layers together

    def over(self, below: Layer) -> Layer:
        """This layer on top of another one."""
        return Layer(self.tone + below.tone * (1 - self.cover), self.cover + below.cover * (1 - self.cover))

    # ------------------------------------------------------------ moving what is painted

    def bent(self, dx: ArrayLike, dy: ArrayLike) -> Layer:
        """Everything moved by (dx, dy) picture points, which may be different at every point of the layer."""
        line = np.arange(DRAWING_SIZE, dtype=np.float32)
        across = _sampling_place(line[None, :] - np.asarray(dx, np.float32) * np.float32(SCALE))
        down = _sampling_place(line[:, None] - np.asarray(dy, np.float32) * np.float32(SCALE))
        neighbours = _Neighbours(across, down)
        return Layer(neighbours.mixed(self.tone), neighbours.mixed(self.cover))

    def turned(self, turn_deg: float, about: Sequence[float], dx: float = 0, dy: float = 0) -> Layer:
        """Everything turned around a point, clockwise, and then moved by (dx, dy) picture points."""
        if not (turn_deg or dx or dy):
            return self
        center, turn = (np.array(about, float) + 0.5) * SCALE, np.radians(turn_deg)
        # from where a point is to where it was
        back = np.array([[np.cos(turn), np.sin(turn)], [-np.sin(turn), np.cos(turn)]])
        shift_x, shift_y = center - back @ (center + np.array([dx, dy]) * SCALE)
        matrix = (back[0, 0], back[0, 1], shift_x, back[1, 0], back[1, 1], shift_y)

        def transformed(values: np.ndarray) -> np.ndarray:
            """The turned values."""
            image = Image.fromarray(values.astype(np.float32))
            return np.asarray(image.transform(image.size, Image.AFFINE, matrix, Image.BILINEAR))

        return Layer(transformed(self.tone), transformed(self.cover))


def _nothing() -> np.ndarray:
    """An array of zeros as large as a layer."""
    return np.zeros((DRAWING_SIZE, DRAWING_SIZE), np.float32)


def mask_of(outline: ArrayLike, softness: float = 0) -> np.ndarray:
    """A mask that is 1 inside an outline and 0 outside, with smooth edges."""
    return Layer().area(outline, 1, softness).cover


def picture_grid() -> tuple[np.ndarray, np.ndarray]:
    """x and y of every point of a layer, in picture points."""
    y, x = np.mgrid[0:DRAWING_SIZE, 0:DRAWING_SIZE].astype(np.float32) / SCALE
    return x, y


def picture_points(values: np.ndarray) -> np.ndarray:
    """One of the points of a layer for each point of the picture, without mixing them as `reduced` does."""
    return values[::SCALE, ::SCALE]


def reduced(values: np.ndarray) -> np.ndarray:
    """From a layer's size to the picture's: each point is the mean of those that lie in it."""
    return values.reshape(PICTURE_SIZE, SCALE, PICTURE_SIZE, SCALE).mean((1, 3))


# ---------------------------------------------------------------- reading between the points of a layer

def _sampling_place(place: np.ndarray) -> np.ndarray:
    """Rounds a place on a layer as a graphics card does, for which such places run from -1 to 1."""
    size, half, one, two = (np.float32(v) for v in (DRAWING_SIZE, 0.5, 1, 2))
    normalized = (place + half) * two / size - one
    return ((normalized + one) * size - one) / two


class _Neighbours:
    """The four points around every place that is asked for, and how much each of them counts.

    The files that the plugin reads were first made on a graphics card. This gives the same numbers down to the last
    bit on any processor: a card multiplies and adds in one step and rounds only once, which is imitated with doubles.
    """

    def __init__(self, across: np.ndarray, down: np.ndarray) -> None:
        """across, down: the places on the layer, as arrays that fit together."""
        last = DRAWING_SIZE - 1
        across, down = np.broadcast_arrays(np.clip(across, 0, last), np.clip(down, 0, last))
        left, top = np.floor(across), np.floor(down)
        right, bottom = left + 1, top + 1
        self._weights = (
            (right - across) * (bottom - down),
            (across - left) * (bottom - down),
            (right - across) * (down - top),
            (across - left) * (down - top),
        )
        columns, rows = left.astype(np.intp), top.astype(np.intp)
        next_columns, next_rows = np.minimum(columns + 1, last), np.minimum(rows + 1, last)
        self._places = ((rows, columns), (rows, next_columns), (next_rows, columns), (next_rows, next_columns))

    def mixed(self, values: np.ndarray) -> np.ndarray:
        """The values at all those places."""
        total = np.float32(0)
        for place, weight in zip(self._places, self._weights):
            product = values[place].astype(np.float64) * weight.astype(np.float64)
            total = (product + total).astype(np.float32)
        return total
