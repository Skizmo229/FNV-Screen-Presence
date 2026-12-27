# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Muggy, put together from his parts."""
from __future__ import annotations

from ...acting.vocabulary import Brow, EyePose, Gaze
from ..common_face import AlertColours, CommonFace, Manners
from ..drawn_face import Look
from ..game_picture import brightness_of, enlarged, tint_of
from ..layer import Layer, mask_of, picture_points
from ..wall import paper_grain, wall_behind
from .brows import draw_brow
from .cup import HANDLE, draw_cup, draw_nose
from .eyes import draw_eyes
from .mouth import draw_mouth

WALL_GAIN = 1.95                # brings his wall to the same tone as Victor's
STEAM_OF_ORIGINAL = [
    (520, 120), (660, 120), (660, 215), (590, 260), (600, 330), (550, 330), (530, 230),
]


class Muggy(CommonFace):
    """Muggy. The cup is at the back; his nose lies over his mouth."""

    who = "muggy"
    original_look = Look("big", eyes=EyePose("open", (-9, -56)))
    lean_point = (500, 640)
    shift = (25, -21)           # the cup in the middle of the glass
    manners = Manners.NEUROTIC
    steam_from = (579, 384)
    # The game has no red picture of him. This is as the police robot's: his cup bright red, his eyes and teeth lighter.
    alert = AlertColours(
        [(0, 8), (44, 46), (60, 62), (85, 90), (100, 113), (110, 124), (121, 127), (255, 255)],
        [(0, 0), (60, 6), (85, 13), (100, 24), (110, 34), (119, 70), (121, 74), (255, 120)],
        [(0, 0), (60, 4), (85, 9), (100, 18), (110, 27), (119, 58), (121, 62), (255, 100)],
    )

    def __init__(self) -> None:
        """Reads the game's picture and draws what stays the same in every look."""
        picture = self.game_picture()
        brightness = brightness_of(picture)
        is_wall = (brightness > 75) & (brightness < 100)        # it tells the colour of the picture
        self.tint = tint_of(picture, brightness, is_wall)
        self.back = draw_cup()
        self.front = draw_nose()

        is_figure = self.back.cover > 0
        for outline in (HANDLE, STEAM_OF_ORIGINAL):
            is_figure |= mask_of(outline) > 0
        self.wall = wall_behind(enlarged(brightness) * WALL_GAIN, picture_points(is_figure))
        self.grain = paper_grain(seed=3)

    def mouth(self, name: str, smile: bool) -> Layer:
        """His mouth."""
        return draw_mouth(name, smile)

    def eyes(self, state: str, gaze: Gaze) -> Layer:
        """Both eyes."""
        return draw_eyes(state, gaze)

    def brow(self, side: int, brow: Brow) -> Layer:
        """One brow."""
        return draw_brow(side, brow)
