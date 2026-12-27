# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The wall behind a face, and the grain of the paper it seems to be printed on.

The faces move, so the wall is needed where the game's picture shows the figure instead of it. It is made from what
can be seen of it around the figure.
"""
from __future__ import annotations

import numpy as np
from PIL import Image
from scipy import ndimage, sparse
from scipy.sparse.linalg import spsolve

from .layer import DRAWING_SIZE, PICTURE_SIZE

RIM = 12                    # points around the figure that are not wall: its lines are blurred there
BLUR = 6                    # takes the noise of the small picture out of the wall
MIN_KNOWN_SHARE = 0.25      # so much of what the blur sees has to be wall
COARSE = 4                  # the hidden part is worked out at a quarter of the size
CLOUDS = ((9, 5), (26, 6))  # the wall's faint clouds: their size in points, and the seed of their random numbers
MOST_CLOUD = 3.0            # how strong they may be, in steps of brightness
FADE_IN = 30                # the clouds that are made up begin softly at the edge of the wall that is known
LIGHT_WALL = 8              # what is this much darker than the wall near the figure is no part of it

FINE_GRAIN, COARSE_GRAIN = 0.7, 2.2     # sizes of the paper's grain, in picture points


def paper_grain(seed: int, fine: float = 0.9, coarse: float = 0.3) -> np.ndarray:
    """Noise as of printed paper, as large as the picture. fine, coarse: how much of each size it has."""
    random = np.random.default_rng(seed)
    noise = ndimage.gaussian_filter(random.normal(size=(PICTURE_SIZE, PICTURE_SIZE)), FINE_GRAIN)
    grain = fine * noise / noise.std()
    if coarse:
        noise = ndimage.gaussian_filter(random.normal(size=(PICTURE_SIZE, PICTURE_SIZE)), COARSE_GRAIN)
        grain = grain + coarse * noise / noise.std()
    return grain.astype(np.float32)


def filled_evenly(values: np.ndarray, hidden: np.ndarray) -> np.ndarray:
    """The values with the hidden ones replaced as smoothly as can be: each is the mean of its four neighbours.

    Nothing at the edge of the array may be hidden.
    """
    result = values.astype(float)
    rows, columns = np.nonzero(hidden)
    count = len(rows)
    number = np.full(hidden.shape, -1)
    number[rows, columns] = np.arange(count)
    # one equation for each hidden point: 4 * itself - its hidden neighbours = the sum of the others
    equations, unknowns, factors = [np.arange(count)], [np.arange(count)], [np.full(count, 4.0)]
    sums = np.zeros(count)
    for down, right in ((0, 1), (0, -1), (1, 0), (-1, 0)):
        neighbour = number[rows + down, columns + right]
        is_hidden = neighbour >= 0
        sums += np.where(is_hidden, 0, result[rows + down, columns + right])
        equations.append(np.nonzero(is_hidden)[0])
        unknowns.append(neighbour[is_hidden])
        factors.append(np.full(is_hidden.sum(), -1.0))
    system = sparse.csc_matrix((np.concatenate(factors), (np.concatenate(equations), np.concatenate(unknowns))))
    result[rows, columns] = spsolve(system, sums)
    return result


def wall_behind(picture: np.ndarray, figure: np.ndarray) -> np.ndarray:
    """The wall of a picture, also where the figure (a mask of the same size) hides it, as large as a layer.

    The figure doesn't cover all of its old place when it moves, and nothing is known of the wall there: it goes on
    evenly from all sides, with the same faint clouds as around it. Without them the place would be seen as a flat spot.
    """
    free = (~ndimage.binary_dilation(figure, iterations=RIM)).astype(np.float32)
    share = ndimage.gaussian_filter(free, BLUR)
    is_known = share > MIN_KNOWN_SHARE
    seen = ndimage.gaussian_filter(picture * free, BLUR)
    known = np.where(is_known, seen / np.maximum(share, MIN_KNOWN_SHARE), 0)

    coarse = np.s_[::COARSE, ::COARSE]
    even = filled_evenly(known[coarse], ~is_known[coarse]).astype(np.float32)
    even = np.asarray(Image.fromarray(even).resize((PICTURE_SIZE, PICTURE_SIZE), Image.BICUBIC))
    fade = np.clip(ndimage.distance_transform_edt(~is_known) / FADE_IN, 0, 1)
    wall = np.where(is_known, known, even + _clouds(known, is_known) * fade).astype(np.float32)
    wall = Image.fromarray(ndimage.gaussian_filter(wall, 3))
    return np.asarray(wall.resize((DRAWING_SIZE, DRAWING_SIZE), Image.BICUBIC), np.float32)


def _clouds(wall: np.ndarray, is_known: np.ndarray) -> np.ndarray:
    """Random clouds that are as strong as those of the wall that is known."""
    near_figure = ndimage.binary_dilation(~is_known, iterations=60) & is_known
    is_light = is_known & (wall > np.median(wall[near_figure]) - LIGHT_WALL)
    light_wall = np.where(is_light, wall, 0)
    clouds = np.zeros_like(wall)
    for size, seed in CLOUDS:
        noise = ndimage.gaussian_filter(np.random.default_rng(seed).normal(size=wall.shape), size)
        share = np.maximum(ndimage.gaussian_filter(is_light.astype(float), size * 2), 0.5)
        around = ndimage.gaussian_filter(light_wall, size * 2) / share
        real = ndimage.gaussian_filter(light_wall, 3) - around
        inner = ndimage.binary_erosion(is_light, iterations=size)
        clouds += noise / noise.std() * min(MOST_CLOUD, 0.6 * real[inner].std())
    return clouds
