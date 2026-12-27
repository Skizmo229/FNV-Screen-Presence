# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""What is behind Yes Man on his two screens. For both, the lines of the game's own picture have to be taken out."""
from __future__ import annotations

import numpy as np
from PIL import Image
from scipy import ndimage

from ...acting.vocabulary import Brow
from ..common_face import BigScreen
from ..drawn_face import SIDES
from ..game_picture import enlarged, read_picture
from ..layer import Layer, picture_points
from ..wall import filled_evenly, wall_behind
from .brows import draw_brow
from .eyes import draw_eyes
from .lines import MIDDLE_X
from .mouth import draw_mouth

WALL_GAIN = 1.95                # brings his wall to the same tone as Victor's
GAME_SCALE = 4                  # our points for one of the game's picture
LINES_BELOW = 236               # darker points of the "alert" picture belong to a line
EDGE_OF_PICTURE = 8             # points at the edge of the game's picture that are dark, but no lines
SEEN = 0.02

BIG_SCREEN_SIZE = (1640, 1024)  # its picture has the proportions of the screen
FACE_MIDDLE = (812, 511)        # where he is on it
FACE_SIZE = 1.2                 # and how large
OWN_MIDDLE = (MIDDLE_X, 500)
TONE_LIKE_LIGHT = 200


def lines_of_original() -> np.ndarray:
    """Where the game's own picture has his lines, as a mask of the picture's size."""
    figure = Layer()
    for part in (draw_eyes("open"), *(draw_brow(side, Brow()) for side in SIDES), draw_mouth("big", True)):
        figure = part.over(figure)
    is_drawn = picture_points(figure.cover) > SEEN
    is_near_drawn = ndimage.binary_dilation(is_drawn[::GAME_SCALE, ::GAME_SCALE], iterations=8)
    inner = np.s_[EDGE_OF_PICTURE:-EDGE_OF_PICTURE, EDGE_OF_PICTURE:-EDGE_OF_PICTURE]
    is_ink = read_picture("yes_man", "alert").mean(-1)[inner] < LINES_BELOW
    is_ink &= is_near_drawn[inner]      # and is no other dark spot
    is_ink = np.kron(np.pad(is_ink, EDGE_OF_PICTURE), np.ones((GAME_SCALE, GAME_SCALE))) > 0
    return is_drawn | is_ink


def draw_wall(brightness: np.ndarray, lines: np.ndarray) -> np.ndarray:
    """The wall on his robot's screen, as large as a layer. brightness: the game's picture."""
    return wall_behind(enlarged(brightness) * WALL_GAIN, lines)


def draw_big_screen(lines: np.ndarray) -> BigScreen:
    """The large screen without him: green, brighter in the middle."""
    green = read_picture("yes_man", "big_screen")
    hidden = ndimage.binary_dilation(lines[::GAME_SCALE, ::GAME_SCALE], iterations=3)

    def without_him(values: np.ndarray) -> np.ndarray:
        """One of the three colours, smooth where he was, as large as our picture of the screen."""
        smooth = ndimage.gaussian_filter(filled_evenly(values, hidden), 1.5)
        return np.asarray(Image.fromarray(smooth.astype(np.float32)).resize(BIG_SCREEN_SIZE, Image.BICUBIC))

    light = np.stack([without_him(green[..., part]) for part in range(3)], -1).clip(0, 255)
    return BigScreen(light, FACE_MIDDLE, FACE_SIZE, TONE_LIKE_LIGHT, OWN_MIDDLE)
