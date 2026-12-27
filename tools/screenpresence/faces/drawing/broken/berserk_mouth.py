# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The mouth of the torn face: his lower face drops, and behind it is a black gap with a few broken teeth.

Throat and teeth are made at the size of the game's picture (256x256), of its own pixels; rows and columns are of that
picture. The line of his lips is given in our points.
"""
from __future__ import annotations

from typing import NamedTuple

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

from ..layer import DRAWING_SIZE, PICTURE_SIZE, SCALE, Layer
from ..shapes import curve
from .berserk_eye import GAME_SCALE, SMALL_SIZE
from .picture import as_tones

# how far his jaw drops with each mouth
JAW_DROP = {
    "closed": 0, "small": 14, "half": 30, "wide": 50, "big": 72, "teeth": 8, "ee": 12, "ch": 10, "n": 10, "oh": 40,
    "ooh": 22, "w": 16, "r": 18, "fv": 8, "l": 24, "th": 14,
}
TEETH_SEEN_FROM = 20            # with a smaller gap there is only darkness

# the gap between his lips: the upper edge of what drops, from the left to the right
LIP = [
    (428, 676), (440, 660), (464, 640), (496, 620), (536, 608), (584, 600), (632, 587), (672, 577), (704, 579),
    (720, 594), (728, 612),
]

DARK_ROWS = range(136, 212)     # what is made dark, and where
DARK_COLUMNS = slice(104, 186)
SMUDGES = np.s_[153:164, 120:150]       # pixels inside his mouth in the original
WHITE_ROWS, WHITE_COLUMNS = (143, 5), (112, 14)     # the smudged white over his lip: from where, and how many

# his broken teeth, corner by corner: the column, and how many rows below the lip
TEETH = [
    [(117, -2), (125, -2), (124.4, 3), (122.6, 5.6), (120.6, 4.4), (118.4, 5.2)],
    [(126.4, -2), (134.4, -2), (133.6, 4.2), (132.4, 8.4), (129.6, 7.2), (128, 8.6), (127, 3.6)],
    [(136, -2), (141.6, -2), (141.2, 2.4), (138.8, 4.6), (136.6, 3.4)],
    [(142.8, -2), (151.6, -2), (150.8, 4.4), (148.6, 6.2), (147.4, 9.6), (144.6, 8.2), (143.4, 4)],
    [(153.6, -2), (158.4, -2), (157.6, 5.6), (155.6, 7.4), (154.2, 4)],
    [(159.4, -2), (167.4, -2), (167.2, 4.4), (164.6, 10.4), (162.2, 8.8), (160.4, 5)],
    [(169, -2), (175.2, -2), (174, 4.2), (171.4, 5.8), (169.6, 3.2)],
]
CRACKS = ((130, 3, 8, 0.3), (147, 2, 6, -0.4), (163, 5, 10, 0.25))      # column, from row, to row, how far they lean
TORN_ROWS = ((153, 1), (157, -2), (158, -2), (165, 2))      # shifted sideways, as the whole picture is torn
TORN_COLUMNS = slice(106, 184)


class Throat(NamedTuple):
    """The tones behind his lips, as large as a layer."""

    dark: np.ndarray
    with_teeth: np.ndarray


def draw_mouth(name: str, tones: np.ndarray, cover: np.ndarray, throat: Throat) -> Layer | None:
    """His lower face, dropped, and the gap above it. None for the shut mouth.

    tones, cover: his whole face, as large as a layer.
    """
    drop = JAW_DROP[name]
    if not drop:
        return None
    lip = curve(LIP)
    left, right = lip[0, 0], lip[-1, 0]
    x = np.arange(DRAWING_SIZE)[None, :] / SCALE
    y = np.arange(DRAWING_SIZE)[:, None] / SCALE
    edge = np.interp(x, *lip.T)
    # nothing drops at the corners, and less and less towards the chin
    fall = drop * np.sin(np.pi * ((x - left) / (right - left)).clip(0, 1)) ** 0.55
    fall = fall * np.exp(-((y - edge).clip(0) / 210) ** 2)
    is_low = (y > edge - 1) & (x > left) & (x < right)
    from_y = np.where(is_low, y - fall, y)      # where each point was before
    is_gap = is_low & (from_y < edge)

    columns = np.repeat(np.arange(DRAWING_SIZE)[None, :], DRAWING_SIZE, 0)
    places = [(from_y * SCALE).ravel(), columns.ravel()]
    dropped = ndimage.map_coordinates(tones, places, order=1, mode="nearest").reshape(tones.shape)
    gap = ndimage.gaussian_filter(is_gap.astype(np.float32), 1.0)
    behind = throat.with_teeth if drop > TEETH_SEEN_FROM else throat.dark
    is_moved = is_low & (y < edge + 330)
    mask = ndimage.gaussian_filter(is_moved.astype(np.float32), 1.2) * cover
    return Layer().fill(mask, dropped * (1 - gap) + behind * gap)


def make_throat(small: np.ndarray) -> Throat:
    """What is behind his lips. small: the game's picture."""
    lip = curve(np.array(LIP, float) / GAME_SCALE)
    lip_row = np.interp(np.arange(SMALL_SIZE), *lip.T)      # for each column
    dark = _darkness(small, lip_row)
    with_teeth = dark.copy()
    for corners in TEETH:
        _add_tooth(with_teeth, small, lip_row, corners)
    for column, first, last, lean in CRACKS:
        for down in range(first, last):
            with_teeth[int(lip_row[column]) + down, int(round(column + lean * down))] *= 0.5
    for row, by in TORN_ROWS:
        with_teeth[row, TORN_COLUMNS] = np.roll(with_teeth[row, TORN_COLUMNS], by)
    return Throat(as_tones(dark), as_tones(with_teeth))


def _darkness(small: np.ndarray, lip_row: np.ndarray) -> np.ndarray:
    """The black of his own mouth with its smudges, in rows that belong together but are a little shifted, as in the
    picture."""
    random = np.random.default_rng(11)
    smudges = small[SMUDGES]
    dark = small.copy()
    width = DARK_COLUMNS.stop - DARK_COLUMNS.start
    shift = 0
    for i, row in enumerate(DARK_ROWS):
        shift += random.integers(-2, 3)
        pixels = smudges[abs(i % 20 - 10)]                  # down and up again through the rows there are
        pixels = np.roll(np.concatenate([pixels, pixels[::-1]]), shift)
        dark[row, DARK_COLUMNS] = np.resize(pixels, width) * (0.6 if random.random() < 0.7 else 0.25)
    below = np.arange(SMALL_SIZE)[:, None] - lip_row[None, :]
    return np.where(below > -3, dark * (below / 4).clip(0.12, 1), dark)     # it comes out of the black of his lip


def _add_tooth(tones: np.ndarray, small: np.ndarray, lip_row: np.ndarray, corners: list[tuple[float, float]]) -> None:
    """Paints a tooth with the smudged white from over his lip."""
    outline = np.array([(x, np.interp(x, np.arange(SMALL_SIZE), lip_row) + down) for x, down in corners])
    image = Image.new("L", (PICTURE_SIZE, PICTURE_SIZE))
    ImageDraw.Draw(image).polygon([tuple(p) for p in (outline + 0.5) * GAME_SCALE], fill=255)
    cover = np.asarray(image.resize((SMALL_SIZE, SMALL_SIZE), Image.BOX), np.float32) / 255
    rows, columns = np.nonzero(cover)
    cover = cover[rows, columns].astype(float)
    left, right = outline[:, 0].min(), outline[:, 0].max()
    down = rows - lip_row[columns]
    white = small[
        WHITE_ROWS[0] + (down + left).astype(int) % WHITE_ROWS[1],
        WHITE_COLUMNS[0] + (columns + left).astype(int) % WHITE_COLUMNS[1],
    ].astype(float)
    # darker at the root and on the far side
    white = white * ((0.22 * down + 0.25).clip(0.1, 1) * (1 - 0.4 * (1 - (right - columns) / 3).clip(0)))
    tones[rows, columns] = tones[rows, columns] * (1 - cover) + white * cover
