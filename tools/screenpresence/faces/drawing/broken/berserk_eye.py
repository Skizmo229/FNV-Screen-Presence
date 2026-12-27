# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The one eye of the torn face: the eyeball without the pupil, the pupil by itself, and an eyelid.

All is made at the size of the game's picture (256x256), of its own pixels; rows and columns are of that picture.
"""
from __future__ import annotations

from typing import NamedTuple

import numpy as np
from scipy import ndimage

from ...acting.vocabulary import Gaze
from ..layer import SCALE, Layer
from .picture import as_mask, as_tones, at_layer_size

SMALL_SIZE = 256
GAME_SCALE = 4                  # our points for one of the game's picture


class PixelShape(NamedTuple):
    """A shape of whole pixels: its first row, and the first and the last pixel of each row from there on."""

    top: int
    spans: list[tuple[int, int]]

    def rows(self) -> list[tuple[int, int, int]]:
        """(row, first pixel, last pixel) for each row."""
        return [(self.top + i, first, last) for i, (first, last) in enumerate(self.spans)]

    def mask(self) -> np.ndarray:
        """True where the shape is."""
        result = np.zeros((SMALL_SIZE, SMALL_SIZE), bool)
        for row, first, last in self.rows():
            result[row, first:last + 1] = True
        return result


EYEBALL = PixelShape(89, [
    (79, 87), (77, 89), (75, 91), (73, 92), (72, 93), (71, 94), (71, 95), (70, 95), (69, 96), (69, 96), (68, 97),
    (68, 96), (68, 94), (68, 93), (70, 92), (73, 92), (76, 91), (80, 90),
])
# it has a flat top and a hook
PUPIL = PixelShape(95, [
    (87, 91), (87, 92), (78, 92), (77, 92), (77, 92), (77, 92), (77, 92), (78, 91), (78, 91), (78, 90), (79, 90),
    (79, 90),
])
PUPIL_BELOW, PUPIL_RANGE = 88, 45       # pixels darker than this belong to the pupil, the more the darker they are
WHITE_ROWS = 91                         # from here on are four rows of the blown-out white, above the pupil

SKIN_FROM = (29, -6)                    # the eyelid is his own skin: so many rows below and columns beside the eye
LID_LINE = 9                            # the brightness of its edge
LIDS = {"half": (96.5, 1.2), "shut": (101.5, 2.6)}      # the row of its edge at the ends, and how much lower its middle
LID_FOLDS = ((73, 80, 94.6, 91.6), (82, 91, 91.2, 92.8))        # two strokes: from column, to column, from row, to row


class _Lid(NamedTuple):
    """An eyelid in one position, as large as a layer."""

    tones: np.ndarray
    cover: np.ndarray


class Eye(NamedTuple):
    """The parts of the eye, as large as a layer."""

    picture: np.ndarray             # the tones of the whole face, for the pixels of the pupil
    eyeball: np.ndarray             # tones without a pupil
    pupil: np.ndarray               # a mask
    shape: np.ndarray               # a mask of the eyeball
    lids: dict[str, _Lid]

    def looking(self, state: str, gaze: Gaze) -> Layer | None:
        """The eye, "open", "half" or "shut", with its pupil moved to the right and down. None: as in the picture."""
        if state == "open" and gaze == (0, 0):
            return None
        if state == "shut":
            return Layer().fill(self.shape, self.lids[state].tones)
        by = (gaze[1] * SCALE, gaze[0] * SCALE)
        picture, pupil = (ndimage.shift(part, by, order=1, mode="nearest") for part in (self.picture, self.pupil))
        tones = self.eyeball * (1 - pupil) + picture * pupil
        if state == "half":         # the lid in front, down to its own rough edge
            lid = self.lids[state]
            tones = tones * (1 - lid.cover) + lid.tones * lid.cover
        return Layer().fill(self.shape, tones)


def make_eye(small: np.ndarray, tones: np.ndarray) -> Eye:
    """The parts of the eye. small: the game's picture. tones: the same as large as a layer."""
    eyeball = _without_pupil(small)
    # its half-dark pixels count half, so that no light rim comes along
    pupil = np.where(PUPIL.mask(), ((PUPIL_BELOW - small) / PUPIL_RANGE).clip(0, 1), 0)
    shape = np.kron(EYEBALL.mask(), np.ones((GAME_SCALE, GAME_SCALE))).astype(np.float32)
    # the edge of the lid is a thick, uneven black line like his others
    rough = ndimage.gaussian_filter1d(np.random.default_rng(5).normal(size=(2, SMALL_SIZE)), 1.3, axis=1) * 1.5
    return Eye(
        picture=tones,
        eyeball=as_tones(eyeball),
        pupil=as_mask(pupil),
        shape=at_layer_size(ndimage.gaussian_filter(shape, 1.6)).clip(0, 1),
        lids={state: _make_lid(small, eyeball, state, rough) for state in LIDS},
    )


def _without_pupil(small: np.ndarray) -> np.ndarray:
    """The picture with the eyeball going on behind the pupil: smudges and streaks of the same rows, mirrored at the
    pupil's edges, and the white from above it where they aren't enough."""
    result = small.copy()
    ball_ends = {row: (first, last) for row, first, last in EYEBALL.rows()}
    for row, first, last in PUPIL.rows():
        ball_first, ball_last = ball_ends[row]
        left = small[row, ball_first:first]
        right = small[row, last + 1:max(ball_last, last + 2) + 1]
        pixels = small[WHITE_ROWS + row % 4, first:last + 1] * 0.94
        count = min(len(left), (last - first + 1) // 2)
        pixels[:count] = pixels[:count] * 0.35 + left[::-1][:count] * 0.65
        count = min(len(right), 3)
        pixels[-count:] = pixels[-count:] * 0.4 + right[:count][::-1] * 0.6
        result[row, first:last + 1] = pixels
    return result


def _make_lid(small: np.ndarray, eyeball: np.ndarray, state: str, rough: np.ndarray) -> _Lid:
    """An eyelid that has come down half or all the way. rough: random numbers for its uneven edge, for each column."""
    is_shut = state == "shut"
    row_at_ends, lower_in_middle = LIDS[state]
    every_column = np.arange(SMALL_SIZE)
    edge = row_at_ends + lower_in_middle * np.sin(((every_column - 69) / 27).clip(0, 1) * np.pi)
    rows, columns = np.nonzero(EYEBALL.mask())
    line_top = (edge - 1.6 + rough[0] * 0.6)[columns]
    line_end = (edge + 1.3 + rough[1])[columns]

    skin = small[rows + SKIN_FROM[0], columns + SKIN_FROM[1]].astype(float)
    skin = skin * (0.42 + 0.38 * np.minimum(1, (rows - 88) / 8))        # darker under the brow
    line = (rows + 0.5 - line_top).clip(0, 1)
    is_below = rows > line_end
    if is_shut:                     # below the line his lower lid is left
        line = line * (line_end - rows + 0.5).clip(0, 1)
        skin = skin * (1 - line) * np.where(is_below, 0.62, 1)
    else:                           # what is below is seen only through the line's own soft edge
        skin = np.where(is_below, 0, skin * (1 - line))
        line = np.where(is_below, 1, line)
    tones, cover = eyeball.copy(), np.zeros((SMALL_SIZE, SMALL_SIZE), np.float32)
    tones[rows, columns] = skin + LID_LINE * line
    cover[rows, columns] = (line_end - rows + 1.0).clip(0, 1)
    _darken_folds(tones)
    return _Lid(as_tones(tones), as_mask(cover))


def _darken_folds(tones: np.ndarray) -> None:
    """The fold above the lid's edge: two strokes that thin out."""
    for first, last, first_row, last_row in LID_FOLDS:
        for column in range(first, last + 1):
            share = (column - first) / (last - first)
            height = first_row + (last_row - first_row) * share
            for row in (int(height), int(height) + 1):
                near = max(0, 1 - abs(row - height))
                tones[row, column] *= 1 - 0.75 * near * np.sin(np.pi * (0.12 + 0.8 * share))
