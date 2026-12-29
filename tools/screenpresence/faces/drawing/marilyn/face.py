# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Marilyn, put together from her parts."""
from __future__ import annotations

import numpy as np
from scipy import ndimage

from ...acting.vocabulary import Brow, Gaze
from ..common_face import GREY
from ..drawn_face import SIDES, DrawnFace, Look, stacked
from ..game_picture import brightness_of, enlarged, read_picture
from ..layer import Layer, picture_points
from ..wall import paper_grain, wall_behind
from .brows import draw_brow
from .curl import draw_curl
from .eyes import draw_eyes
from .hair import draw_flips, draw_hair
from .jewellery import draw_earrings
from .mouth import PURSED, draw_mouth
from .sides import AXIS_X
from .skin import draw_front, draw_skin

WALL_GAIN = 1.8                 # her wall is as light as the police robot's
WARM_GREY = np.array([1.051, 0.993, 0.924], np.float32)     # the colour of the police robot's picture
# Which tone of the game's picture is like one of ours, for the colours of a fight: ink; lips and lids; shadows and the
# wall; skin; the shine of her hair.
OUR_TONES = (0, 8, 45, 76, 84, 105, 118)
GAME_TONES = (0, 10, 70, 96, 108, 153, 182)
ALERT_LIGHT = 0.72              # her red picture in the game is lighter than those of the others
COMPARED_TONES = 24
LIKE = 2.5                      # greys that are this near to each other count as one


class Marilyn(DrawnFace):
    """Marilyn. From the back: the ends of her hair, hair, face, mouth, eyes, brows, her outline, earrings, curl."""

    who = "marilyn"
    original_look = Look(PURSED)
    lean_point = (AXIS_X, 660)
    shift = (5, 15)             # in the middle of the glass

    def __init__(self) -> None:
        """Reads the game's picture and draws what stays the same in every look."""
        self.tint = WARM_GREY
        self.flips = draw_flips()
        self.hair, hair_mask = draw_hair()
        self.earrings = draw_earrings()
        skin, self.skin_mask = draw_skin()
        self.skin = skin.only(self.skin_mask)
        self.front = draw_front(self.hair, self.skin_mask)
        self.curl, curl_mask = draw_curl()

        figure = np.maximum.reduce([hair_mask, curl_mask, self.skin_mask, *(flip.layer.cover for flip in self.flips)])
        brightness = brightness_of(self.game_picture())
        self.wall = wall_behind(enlarged(brightness) * WALL_GAIN, picture_points(figure) > 0)
        self.grain = paper_grain(seed=52)

    def mouth(self, name: str, smile: bool) -> Layer:
        """Her mouth. Like her eyes and brows it ends where her face does."""
        return draw_mouth(name, smile).only(self.skin_mask)

    def eyes(self, state: str, gaze: Gaze) -> Layer:
        """Both eyes."""
        return draw_eyes(state, gaze).only(self.skin_mask)

    def brow(self, side: int, brow: Brow) -> Layer:
        """One brow."""
        return draw_brow(side, brow).only(self.skin_mask)

    def alert_colours(self, brightness: np.ndarray) -> np.ndarray:
        """Red, green and blue in a fight, for a brightness as it is in the file.

        The game has two pictures of her, and comparing them says what becomes of each grey.
        """
        usual = ndimage.gaussian_filter(self.game_picture() @ GREY.astype(np.float32), 0.7)
        alert = ndimage.gaussian_filter(read_picture(self.who, "alert"), (0.7, 0.7, 0))
        greys = np.unique(np.quantile(usual, np.linspace(0.002, 0.998, COMPARED_TONES)).round())
        tones = np.interp(self.colours(brightness) @ GREY, OUR_TONES, GAME_TONES)
        parts = []
        for part in range(3):
            shown = [np.median(alert[np.abs(usual - grey) < LIKE][:, part]) for grey in greys]
            parts.append(np.interp(tones, [0, *greys], [0, *np.maximum.accumulate(shown)]))
        return np.stack(parts, -1) * ALERT_LIGHT

    def figure(self, look: Look) -> Layer:
        """All of her, with her hair and her earrings hanging still."""
        return stacked(
            *(flip.layer for flip in self.flips),
            self.hair,
            self.skin,
            self.mouth(look.mouth, look.smile),
            self.eyes(*look.eyes),
            *(self.brow(side, brow) for side, brow in zip(SIDES, (look.left_brow, look.right_brow))),
            self.front,
            *(earring.layer for earring in self.earrings),
            self.curl.layer,
        )
