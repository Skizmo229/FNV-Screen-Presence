# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The soldier, put together from his parts."""
from __future__ import annotations

import numpy as np

from ...acting.vocabulary import Brow, Gaze
from ..drawn_face import DrawnFace, Look, Point, stacked
from ..game_picture import brightness_of, enlarged, tint_of
from ..layer import Layer, mask_of, picture_points
from ..shapes import turned_point
from ..smoke import SOLDIERS_SMOKE, draw_smoke
from ..wall import paper_grain, wall_behind
from .brows import WRINKLED_ABOVE, draw_brows, draw_wrinkles
from .chin_straps import draw_chin_straps
from .cigar import ASHES, BODY, EMBER, LIP_POINT, draw_cigar, rest_of
from .eyes import draw_eyes
from .head import draw_head, draw_nose
from .helmet import draw_helmet, draw_helmet_inside
from .jaw import draw_jaw, jaw_outline

WALL_GAIN = 1.95                # brings his wall to the same tone as Victor's
LIGHT = 100                     # brighter points of the picture tell its colour
HELMET_TURN_DEG = 2.5           # of one step of a brow's turn, whose numbers are used for his helmet
HELMET_MIDDLE = (520, 420)      # it turns around this point
STRAP_END_OF_ORIGINAL = [(728, 790), (800, 790), (802, 890), (744, 890)]    # ours is shorter


class Army(DrawnFace):
    """The soldier.

    From the back: inside of the helmet, left strap, head, jaw with the mouth, nose, eyes, brows, cigar, right strap,
    helmet.
    """

    who = "army"
    lean_point = (520, 720)
    original_look = Look(smile=False)
    wears_hat = True
    shift = (6, 9)              # his whole head in the middle of the glass, with as much room above as below

    def __init__(self) -> None:
        """Reads the game's picture and draws what stays the same in every look."""
        picture = self.game_picture()
        brightness = brightness_of(picture)
        self.tint = tint_of(picture, brightness, brightness > LIGHT)
        self.helmet_inside = draw_helmet_inside()
        self.straps = draw_chin_straps()
        self.head, self._skin = draw_head()
        self.nose = draw_nose()
        self.helmet = draw_helmet()

        layers = (self.head, self.helmet, self.helmet_inside, *(strap.layer for strap in self.straps))
        outlines = (jaw_outline(), BODY + ASHES, STRAP_END_OF_ORIGINAL)
        figure = np.max([layer.cover for layer in layers] + [mask_of(outline) for outline in outlines], 0)
        self.wall = wall_behind(enlarged(brightness) * WALL_GAIN, picture_points(figure) > 0)
        self.grain = paper_grain(seed=38)

    @staticmethod
    def jaw(name: str, smile: bool) -> Layer:
        """His jaw with a mouth, without the cigar."""
        return draw_jaw(name, smile)

    def eyes(self, state: str, gaze: Gaze) -> Layer:
        """Both eyes."""
        return draw_eyes(state, gaze, self._skin)

    @staticmethod
    def brows(brows: Brow) -> Layer:
        """Both brows."""
        return draw_brows(brows)

    @staticmethod
    def wrinkles() -> Layer:
        """The wrinkles above raised brows."""
        return draw_wrinkles()

    @staticmethod
    def turned_helmet(part: Layer, helmet: Brow) -> Layer:
        """The helmet or its inside, raised and turned."""
        return part.turned(helmet.turn * HELMET_TURN_DEG, HELMET_MIDDLE, 0, -helmet.up)

    @staticmethod
    def with_helmet(point: Point, helmet: Brow) -> Point:
        """Where a point of the helmet goes when it is raised and turned."""
        x, y = turned_point(point, 0, -helmet.up, helmet.turn * HELMET_TURN_DEG, HELMET_MIDDLE)
        return x, y

    def figure(self, look: Look) -> Layer:
        """All of him, with his straps hanging straight down."""
        helmet, brows = look.left_brow, look.right_brow
        left_strap, right_strap = (self._hanging(strap.layer, strap.hook, helmet) for strap in self.straps)
        rest = rest_of(look.mouth, look.smile)
        return stacked(
            self.turned_helmet(self.helmet_inside, helmet),
            left_strap,
            self.head,
            self.jaw(look.mouth, look.smile),
            self.nose,
            self.eyes(*look.eyes),
            self.brows(brows),
            self.wrinkles() if brows.up > WRINKLED_ABOVE else None,
            draw_cigar(int(np.floor(rest.hang_deg + 0.5)), rest.dy),       # the file has one for every whole degree
            right_strap,
            self.turned_helmet(self.helmet, helmet),
        )

    def _hanging(self, strap: Layer, hook: Point, helmet: Brow) -> Layer:
        """A strap whose hook has gone along with the helmet."""
        x, y = self.with_helmet(hook, helmet)
        return strap.turned(0, hook, x - hook[0], y - hook[1])

    def smoke(self, look: Look, shift: Point) -> Layer:
        """The smoke of his cigar."""
        rest = rest_of(look.mouth, look.smile)
        upright = turned_point(EMBER, 0, rest.dy, -rest.hang_deg, LIP_POINT)
        right, down = look.head.right + shift[0], look.head.down + shift[1]
        ember = turned_point(upright, right, down, look.head.lean_deg, self.lean_point)
        return draw_smoke(ember, SOLDIERS_SMOKE)
