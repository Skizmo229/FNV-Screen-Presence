# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The faces whose files are all of one kind (FACE0002): Yes Man, Muggy and the broken robots of Old World Blues.

From the back they are: back, mouth, front, eyes, brows. Any of these may be missing. What else such a face has is in
its file too: how it looks in a fight, how it waits, where steam rises, and the large screen in the penthouse.
A new face should be of this kind.
"""
from __future__ import annotations

from abc import abstractmethod
from enum import IntEnum
from typing import ClassVar, NamedTuple

import numpy as np

from ..acting.vocabulary import Brow, Gaze
from .drawn_face import SIDES, DrawnFace, Look, Point, stacked
from .layer import Layer

GREY = np.array([0.299, 0.587, 0.114])      # how much red, green and blue count for the grey of a colour
Steps = list[tuple[float, float]]


class Manners(IntEnum):
    """How a face waits while nobody talks. The plugin has a table for each of these (faces/manners.cpp)."""

    FRIENDLY = 0
    YES_MAN = 1
    NEUROTIC = 2
    BROKEN = 3


class AlertColours(NamedTuple):
    """The red picture of a fight: what becomes of each grey, as (grey, value) with straight lines between them."""

    red: Steps
    green: Steps
    blue: Steps


# as the game's "alert" pictures of Victor and Jane show it
USUAL_ALERT = AlertColours(
    [(0, 10), (44, 60), (56, 74), (70, 93), (85, 110), (103, 122), (121, 126), (255, 255)],
    [(0, 0), (44, 8), (56, 12), (70, 21), (85, 32), (103, 44), (121, 50), (142, 55), (255, 90)],
    [(0, 0), (44, 5), (56, 8), (70, 16), (85, 27), (103, 35), (121, 39), (142, 42), (255, 70)],
)


class BigScreen(NamedTuple):
    """The large screen in the penthouse of the Lucky 38, which shows this face too."""

    light: np.ndarray           # the screen without the face: rows, columns, and red, green, blue
    face_middle: Point          # where the middle of the face is on it
    face_size: float            # how large the face is there, compared with the robot's screen
    tone_like_light: float      # the tone of the drawing that is as bright as the screen; darker ones shade it
    own_middle: Point           # the middle of the face in its drawing


class CommonFace(DrawnFace):
    """A face of the common kind."""

    manners: ClassVar[Manners]
    alert: ClassVar[AlertColours] = USUAL_ALERT
    steam_from: ClassVar[Point | None] = None       # where steam rises
    big_screen: BigScreen | None = None
    back: Layer | None = None
    front: Layer | None = None

    @abstractmethod
    def mouth(self, name: str, smile: bool) -> Layer | None:
        """A mouth."""

    @abstractmethod
    def eyes(self, state: str, gaze: Gaze) -> Layer | None:
        """Both eyes."""

    @abstractmethod
    def brow(self, side: int, brow: Brow) -> Layer | None:
        """One brow."""

    def alert_colours(self, brightness: np.ndarray) -> np.ndarray:
        """Red, green and blue in a fight, for a brightness as it is in the file."""
        grey = self.colours(brightness) @ GREY
        return np.stack([np.interp(grey, *zip(*steps)) for steps in self.alert], -1)

    def figure(self, look: Look) -> Layer:
        """All parts together."""
        brows = zip(SIDES, (look.left_brow, look.right_brow))
        return stacked(
            self.back,
            self.mouth(look.mouth, look.smile),
            self.front,
            self.eyes(*look.eyes),
            *(self.brow(side, brow) for side, brow in brows),
        )
