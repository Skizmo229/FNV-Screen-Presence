# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The police robot, put together from his parts."""
from __future__ import annotations

from ...acting.vocabulary import Brow, Gaze
from ..drawn_face import DrawnFace, Look, stacked
from ..game_picture import brightness_of, enlarged, tint_of
from ..layer import Layer, mask_of, picture_points
from ..wall import paper_grain, wall_behind
from .eyes import draw_brows, draw_eyes
from .hat import HAT_MIDDLE, draw_hat, turned_hat
from .head import draw_head, draw_nose
from .jaw import chin_outline, draw_jaw

WALL_GAIN = 1.95                # brings his wall to the same tone as Victor's
LIGHT = 100                     # brighter points of the picture tell its colour
HAT_TURN_DEG = 2.5              # of one step of a brow's turn, whose numbers are used for his hat


class Police(DrawnFace):
    """The police robot. From the back: head, jaw with the mouth, nose, eyes, brows, hat."""

    who = "police"
    lean_point = (505, 700)
    original_look = Look(smile=False)
    wears_hat = True
    shift = (8, -29)            # in the middle of the glass, with as much room above him as below

    def __init__(self) -> None:
        """Reads the game's picture and draws what stays the same in every look."""
        picture = self.game_picture()
        brightness = brightness_of(picture)
        self.tint = tint_of(picture, brightness, brightness > LIGHT)
        self.head = draw_head()
        self.nose = draw_nose()
        self.hat = draw_hat()

        is_figure = (self.head.cover > 0) | (self.hat.cover > 0) | (mask_of(chin_outline()) > 0)
        self.wall = wall_behind(enlarged(brightness) * WALL_GAIN, picture_points(is_figure))
        self.grain = paper_grain(seed=38)

    @staticmethod
    def jaw(name: str, smile: bool) -> Layer:
        """His jaw with a mouth."""
        return draw_jaw(name, smile)

    @staticmethod
    def eyes(state: str, gaze: Gaze) -> Layer:
        """Both eyes."""
        return draw_eyes(state, gaze)

    @staticmethod
    def brows(brows: Brow) -> Layer:
        """Both brows."""
        return draw_brows(brows)

    def turned_hat(self, turn: int) -> Layer:
        """His hat, turned by one of the steps that a brow can be turned."""
        return turned_hat(self.hat, turn * HAT_TURN_DEG)

    def figure(self, look: Look) -> Layer:
        """All of him."""
        hat, brows = look.left_brow, look.right_brow
        return stacked(
            self.head,
            self.jaw(look.mouth, look.smile),
            self.nose,
            self.eyes(*look.eyes),
            self.brows(brows),
            self.turned_hat(hat.turn).turned(0, HAT_MIDDLE, 0, -hat.up),
        )
