# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Victor, put together from his parts."""
from __future__ import annotations

import numpy as np

from .... import config
from ...acting.vocabulary import Brow, Gaze
from ..drawn_face import SIDES, DrawnFace, Look, Point, stacked
from ..game_picture import brightness_of
from ..layer import PICTURE_SIZE, Layer, picture_grid
from ..shapes import turned_point
from ..smoke import VICTORS_SMOKE, draw_smoke
from ..wall import paper_grain
from .brows import draw_brow
from .cigarette import EMBER, LIP_POINT, draw_cigarette, draw_lip_in_front, hold_of, rest_of
from .eyes import draw_eyes
from .head import draw_head
from .lips import with_jaw
from .mouth import paint_mouth
from .neckerchief import draw_neck, draw_neckerchief
from .outlines import find_outlines
from .wall import draw_wall

BRIGHTNESS_STEP = 5             # the colour of the picture is measured for every so many steps of brightness
BRIGHTEST_MEASURED = 126
ENOUGH_POINTS = 300             # of a brightness, to tell its colour
SMOKE_BRIGHTNESS = 220          # the smoke is brighter than anything in the original


class Victor(DrawnFace):
    """Victor's picture has its own tones: they are those of the game's file, and each brightness has its own tint."""

    who = "victor"
    lean_point = (470, 610)
    gain = 1

    def __init__(self) -> None:
        """Reads the game's picture and draws what stays the same in every look."""
        picture = self.game_picture()
        if len(picture) != PICTURE_SIZE:
            raise config.NotConfigured(
                f"faces/victor/neutral.dds in the workspace has {len(picture)} rows; it has to be enlarged to "
                f"{PICTURE_SIZE}, because his lines are traced (docs/WORKSPACE.md)"
            )
        brightness = brightness_of(picture)
        self._ramp = _colour_ramp(picture, brightness)
        outlines = find_outlines(brightness)
        self.neckerchief = draw_neckerchief(outlines)
        self.head = draw_head(outlines)
        neck = draw_neck()          # it never moves, so it is part of the wall
        self.wall = neck.tone + draw_wall(brightness, outlines.is_near_wall) * (1 - neck.cover)
        self.grain = paper_grain(seed=11)

    def colours(self, brightness: np.ndarray) -> np.ndarray:
        """Red, green and blue for a brightness as it is in the file."""
        measured, colours = self._ramp
        return np.stack([np.interp(brightness, measured, colours[:, part], left=0) for part in range(3)], -1)

    def head_with_mouth(self, mouth: str, smile: bool) -> Layer:
        """His head with this mouth and the jaw that goes with it, but no eyes, brows or cigarette."""
        head = with_jaw(self.head, mouth)
        paint_mouth(head, mouth, smile)
        return head

    @staticmethod
    def eyes(state: str, gaze: Gaze) -> Layer:
        """Both eyes."""
        return draw_eyes(state, gaze)

    @staticmethod
    def brow(side: int, brow: Brow) -> Layer:
        """One brow."""
        return draw_brow(side, brow)

    def figure(self, look: Look) -> Layer:
        """His head."""
        head = self.head_with_mouth(look.mouth, look.smile)
        rest = rest_of(look.mouth, look.smile)
        return stacked(
            head,
            self.eyes(*look.eyes),
            *(self.brow(side, brow) for side, brow in zip(SIDES, (look.left_brow, look.right_brow))),
            draw_cigarette(hold_of(look.mouth), rest.hang_deg, rest.dx, rest.dy),
            draw_lip_in_front(head, look.mouth, look.smile),
        )

    def on_glass(self, look: Look, shift: Point) -> Layer:
        """His leaning head, and the neckerchief, which doesn't lean with it."""
        figure = self.figure(look)
        # The neckerchief goes around his neck, but it is under his jaw: there, his head is in front of it again.
        x, y = picture_grid()
        is_neck = (x < 444) & (y > 562 + (x - 412) * 7 / 29)
        jaw = self.leaning(figure.only(~is_neck), look.head, shift).only(self.neckerchief.cover > 0)
        head = self.leaning(figure, look.head, shift)
        return stacked(head, self.neckerchief, jaw)

    def smoke(self, look: Look, shift: Point) -> Layer:
        """The smoke of his cigarette."""
        rest = rest_of(look.mouth, look.smile)
        upright = turned_point(EMBER, rest.dx, rest.dy, rest.hang_deg, LIP_POINT)
        ember = turned_point(upright, look.head.right, look.head.down, look.head.lean_deg, self.lean_point)
        return draw_smoke(ember, VICTORS_SMOKE)


def _colour_ramp(picture: np.ndarray, brightness: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    """What colour the points of each brightness have on average: (brightnesses, their red, green and blue)."""
    steps = np.arange(0, BRIGHTEST_MEASURED, BRIGHTNESS_STEP)
    step_of = np.digitize(brightness, steps)
    used = [i for i in range(1, len(steps)) if (step_of == i).sum() > ENOUGH_POINTS]
    measured = np.array([brightness[step_of == i].mean() for i in used])
    colours = np.array([picture[step_of == i].mean(0) for i in used])
    smoke_colour = colours[-1] / measured[-1] * SMOKE_BRIGHTNESS
    return np.append(measured, SMOKE_BRIGHTNESS), np.concatenate([colours, [smoke_colour]])
