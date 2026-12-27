# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Jane, put together from her parts."""
from __future__ import annotations

from ...acting.vocabulary import Brow, Gaze
from ..drawn_face import SIDES, DrawnFace, Look, stacked
from ..game_picture import brightness_of, enlarged, tint_of
from ..layer import Layer, mask_of, picture_points
from ..wall import paper_grain, wall_behind
from .brows import draw_brow
from .eyes import draw_eyes
from .hair import draw_front_hair, draw_hair
from .jewellery import draw_earrings, draw_flower
from .mouth import draw_mouth
from .skin import draw_skin

WALL_GAIN = 1.5                 # brings her wall, which is lighter than Victor's, to the same tone on the screen
LIGHT = 100                     # brighter points of the picture tell its colour
# where the game's picture has more of her than ours: a curl at the top, and her chin
MORE_OF_FIGURE = (
    [(300, 260), (330, 260), (330, 300), (300, 300)],
    [(400, 680), (580, 680), (570, 745), (400, 745)],
)


class Jane(DrawnFace):
    """Jane. From the back: hair, earrings, face, mouth, eyes, brows, the hair in front of them, flower."""

    who = "jane"
    lean_point = (488, 690)
    shift = (24, -12)           # as much room above her hair as below it, and her face in the middle

    def __init__(self) -> None:
        """Reads the game's picture and draws what stays the same in every look."""
        picture = self.game_picture()
        brightness = brightness_of(picture)
        self.tint = tint_of(picture, brightness, brightness > LIGHT)
        self.hair = draw_hair()
        self.earrings = draw_earrings()
        self.skin, skin_mask = draw_skin()
        self.front_hair = draw_front_hair(self.hair, skin_mask)
        self.flower = draw_flower()

        is_figure = (self.hair.cover > 0) | (self.flower.cover > 0)
        for outline in MORE_OF_FIGURE:
            is_figure |= mask_of(outline) > 0
        self.wall = wall_behind(enlarged(brightness) * WALL_GAIN, picture_points(is_figure))
        self.grain = paper_grain(seed=38)

    @staticmethod
    def mouth(name: str, smile: bool) -> Layer:
        """Her mouth."""
        return draw_mouth(name, smile)

    @staticmethod
    def eyes(state: str, gaze: Gaze) -> Layer:
        """Both eyes."""
        return draw_eyes(state, gaze)

    @staticmethod
    def brow(side: int, brow: Brow) -> Layer:
        """One brow."""
        return draw_brow(side, brow)

    def figure(self, look: Look) -> Layer:
        """All of her, with her earrings hanging straight down."""
        return stacked(
            self.hair,
            *(earring.layer for earring in self.earrings),
            self.skin,
            self.mouth(look.mouth, look.smile),
            self.eyes(*look.eyes),
            *(self.brow(side, brow) for side, brow in zip(SIDES, (look.left_brow, look.right_brow))),
            self.front_hair,
            self.flower,
        )
