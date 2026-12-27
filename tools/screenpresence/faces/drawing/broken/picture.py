# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The game's small, scratched pictures, made larger, and in front of a wall so that they can move as a whole."""
from __future__ import annotations

from typing import ClassVar, NamedTuple

import numpy as np
from PIL import Image
from scipy import ndimage

from ...acting.vocabulary import Brow, Gaze
from ..common_face import CommonFace, Manners
from ..game_picture import SCREEN_GAIN, brightness_of, tint_of
from ..layer import DRAWING_SIZE, PICTURE_SIZE, Layer, picture_grid
from ..wall import paper_grain

LIGHT = 70                      # brighter points of the picture tell its colour
SOFT_EDGE = 0.16                # of the figure, as a share of its radius


class Figure(NamedTuple):
    """The ellipse that holds what isn't wall: its middle and its radii."""

    x: float
    y: float
    radius_x: float
    radius_y: float


def larger(small: np.ndarray) -> np.ndarray:
    """A picture of the game's size four times as large, without its blocks: crisp at strong edges, smooth elsewhere."""
    image = Image.fromarray(small.astype(np.float32)).resize((PICTURE_SIZE, PICTURE_SIZE), Image.LANCZOS)
    crisp = np.asarray(image, np.float32)
    soft = ndimage.gaussian_filter(crisp, 2.2)
    edge = (np.abs(crisp - ndimage.gaussian_filter(crisp, 7)) / 14).clip(0, 1)
    return (soft + (crisp - soft) * (1.0 + 1.1 * edge)).clip(0, 255)


def at_layer_size(picture: np.ndarray) -> np.ndarray:
    """From the size of our pictures to that of a layer."""
    image = Image.fromarray(picture.astype(np.float32))
    return np.asarray(image.resize((DRAWING_SIZE, DRAWING_SIZE), Image.BICUBIC), np.float32)


def as_tones(small: np.ndarray) -> np.ndarray:
    """Brightnesses at the game's size, as the tones of a layer."""
    return at_layer_size(larger(small) * SCREEN_GAIN)


def as_mask(small: np.ndarray) -> np.ndarray:
    """A mask at the game's size, as one of a layer."""
    return (at_layer_size(larger(small * 255.0)) / 255).clip(0, 1)


class BrokenFace(CommonFace):
    """What both have in common. Unless a subclass says otherwise, nothing of the picture moves by itself."""

    who = "broken"
    lean_point = (500, 700)
    manners = Manners.BROKEN
    where: ClassVar[Figure]

    def __init__(self) -> None:
        """Reads the game's picture, and makes a wall of its own tones and streaks to lay it on."""
        picture = self.game_picture()
        self.small = brightness_of(picture)
        self.tint = tint_of(picture, self.small, self.small > LIGHT)
        tones = larger(self.small) * SCREEN_GAIN
        self.tones = at_layer_size(tones)

        x, y = picture_grid()
        figure = self.where
        distance = np.hypot((x - figure.x) / figure.radius_x, (y - figure.y) / figure.radius_y)
        self.cover = ((1.0 - distance) / SOFT_EDGE).clip(0, 1)
        self.back = Layer(self.tones * self.cover, self.cover)

        streaks = ndimage.gaussian_filter1d(tones, 90, axis=1, mode="nearest")
        empty = at_layer_size(ndimage.gaussian_filter(tones, 60) * 0.5 + streaks * 0.5)
        is_hidden = ndimage.gaussian_filter(self.cover, 20)
        self.wall = self.tones * (1 - is_hidden) + empty * is_hidden
        self.grain = paper_grain(seed=13, fine=0.8, coarse=0)

    def mouth(self, name: str, smile: bool) -> Layer | None:
        """No mouth."""
        return None

    def eyes(self, state: str, gaze: Gaze) -> Layer | None:
        """No eyes."""
        return None

    def brow(self, side: int, brow: Brow) -> None:
        """No brows."""
        return None
