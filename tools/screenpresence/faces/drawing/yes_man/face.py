# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Yes Man, put together from his parts."""
from __future__ import annotations

from ...acting.vocabulary import Brow, Gaze
from ..common_face import CommonFace, Manners
from ..drawn_face import Look
from ..game_picture import brightness_of, tint_of
from ..layer import Layer
from ..wall import paper_grain
from .brows import draw_brow
from .eyes import draw_eyes
from .lines import MIDDLE_X
from .mouth import draw_mouth
from .screens import draw_big_screen, draw_wall, lines_of_original


class YesMan(CommonFace):
    """Yes Man. He has neither back nor front: his parts lie directly on the wall."""

    who = "yes_man"
    original_look = Look("big")
    lean_point = (MIDDLE_X, 640)
    shift = (7, -8)             # in the middle of the glass
    manners = Manners.YES_MAN

    def __init__(self) -> None:
        """Reads the game's pictures and makes the wall and the large screen behind him."""
        picture = self.game_picture()
        brightness = brightness_of(picture)
        is_wall = (brightness > 85) & (brightness < 130)        # it tells the colour of the picture
        self.tint = tint_of(picture, brightness, is_wall)
        lines = lines_of_original()
        self.wall = draw_wall(brightness, lines)
        self.grain = paper_grain(seed=76)
        self.big_screen = draw_big_screen(lines)

    def mouth(self, name: str, smile: bool) -> Layer:
        """His mouth."""
        return draw_mouth(name, smile)

    def eyes(self, state: str, gaze: Gaze) -> Layer:
        """Both eyes."""
        return draw_eyes(state, gaze)

    def brow(self, side: int, brow: Brow) -> Layer:
        """One brow."""
        return draw_brow(side, brow)
