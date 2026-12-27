# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Traces the ink lines of the game's picture of Victor.

The lines of the original are rough at the edges. They become outlines, which are smoothed, but keep their corners and
their narrow bows, and are filled again at the size of a layer.
"""
from __future__ import annotations

import contourpy
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

from ..layer import DRAWING_SIZE, SCALE

INK_BELOW = 20                  # darker points belong to a line
SMALLEST_AREA = 40              # smaller spots, in square points, are dirt
SPACING = 0.5                   # of the points of a smoothed outline
SHORT_OUTLINE = 40              # a shorter one is only smoothed a little
FILL_SCALE = 3                  # the outlines are filled this much larger than a layer, for their soft edges


def nearest_mean(values: np.ndarray, is_free: np.ndarray, sizes: tuple[int, ...], min_share: float) -> np.ndarray:
    """At every point the mean of the free values around it, from as near as possible; NaN if none are near enough.

    is_free: 1 where a value counts, 0 where it doesn't. sizes: how far to look, from near to far. min_share: how much
    of what is looked at has to be free.
    """
    result = np.full_like(values, np.nan)
    for size in sizes:
        total, share = ndimage.gaussian_filter(values * is_free, size), ndimage.gaussian_filter(is_free, size)
        is_new = np.isnan(result) & (share > min_share)
        result[is_new] = total[is_new] / share[is_new]
    return result


def traced_ink(brightness: np.ndarray) -> np.ndarray:
    """The lines of a picture as a mask of the size of a layer."""
    outlines = []
    for line in contourpy.contour_generator(z=np.pad(_ink_of(brightness), 1)).lines(0.5):
        line = line - 1
        area = 0.5 * np.sum(line[:-1, 0] * line[1:, 1] - line[1:, 0] * line[:-1, 1])
        if abs(area) >= SMALLEST_AREA:
            outlines.append(_evened(line[:-1]))
    return _filled_by_turns(outlines)


def _ink_of(brightness: np.ndarray) -> np.ndarray:
    """How much ink is at every point, from 0 to 1: how dark it is, compared with the tone beside the line."""
    near_ink = ndimage.binary_dilation(brightness < INK_BELOW, iterations=3)
    beside = nearest_mean(brightness, (~near_ink).astype(np.float32), (3, 6, 12, 24, 48), 0.05)
    tone = np.where(near_ink, ndimage.gaussian_filter(beside, 1.5), ndimage.gaussian_filter(brightness, 2))
    return ndimage.gaussian_filter(((tone - brightness) / (tone - 3)).clip(0, 1), 1.0)


def _filled_by_turns(outlines: list[np.ndarray]) -> np.ndarray:
    """A mask of the outlines: what is inside an odd number of them is ink (outline, hole, outline in the hole ...)."""
    size = DRAWING_SIZE * FILL_SCALE
    is_ink = np.zeros((size, size), bool)
    for outline in outlines:
        image = Image.new("1", (size, size))
        ImageDraw.Draw(image).polygon([tuple(p) for p in (outline + 0.5) * SCALE * FILL_SCALE], fill=1)
        is_ink ^= np.asarray(image)
    return is_ink.reshape(DRAWING_SIZE, FILL_SCALE, DRAWING_SIZE, FILL_SCALE).mean((1, 3), dtype=np.float32)


def _evened(outline: np.ndarray) -> np.ndarray:
    """Takes the wobble out of a closed outline, but leaves its corners."""
    around = np.concatenate([outline, outline[:1]])
    distance = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(around, axis=0).T))])
    length = distance[-1]
    places = np.linspace(0, length, max(12, int(length / SPACING)), endpoint=False)
    line = np.stack([np.interp(places, distance, around[:, axis]) for axis in (0, 1)], 1)
    if length < SHORT_OUTLINE:
        return _smoothed(line, 1.2)
    # how much each point belongs to a corner, and how much to a narrow bow
    corner = _spread(_turn_deg(_smoothed(line, 1.6), 10), 34, 62, 9)
    bow = _spread(_turn_deg(_smoothed(line, 5), 40), 22, 48, 41)
    smooth = _smoothed(line, 16) * (1 - bow) + _smoothed(line, 5) * bow
    return smooth * (1 - corner) + _smoothed(line, 0.8) * corner


def _smoothed(line: np.ndarray, size: float) -> np.ndarray:
    """The closed line, smoothed over so many picture points."""
    return ndimage.gaussian_filter1d(line, size / SPACING, axis=0, mode="wrap")


def _turn_deg(line: np.ndarray, reach: int) -> np.ndarray:
    """How far the line turns within so many points on both sides, at each of its points."""
    before, after = line - np.roll(line, reach, 0), np.roll(line, -reach, 0) - line
    cross = before[:, 0] * after[:, 1] - before[:, 1] * after[:, 0]
    return np.degrees(np.abs(np.arctan2(cross, (before * after).sum(1))))


def _spread(turn_deg: np.ndarray, none_below: float, all_from: float, reach: int) -> np.ndarray:
    """0 to 1 for a turn between these two, and softly on over so many of the neighbouring points."""
    share = ((turn_deg - none_below) / (all_from - none_below)).clip(0, 1)
    share = ndimage.maximum_filter1d(share, reach, mode="wrap")
    return ndimage.gaussian_filter1d(share, reach * 0.6, mode="wrap")[:, None]
