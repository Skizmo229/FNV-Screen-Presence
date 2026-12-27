# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""What all drawn faces have in common: how a look is described, and how the parts become a picture on the screen.

The plugin puts the same parts together while the game runs. Here it is done for previews, and so that the drawings can
be judged before a file is made.

The drawings keep to a few rules, whatever the face:

- Eyes and pupils have the same size in every mood. A change is noticed at once; lids and cheeks that cover more or
  less of them show the mood instead.
- A line is one brush stroke that thins out towards its ends, and it doesn't cross itself.
- What is added to a scratched original (the package `broken`) is made of its own pixels. A clean shape or a flat tone
  would be seen at once as something that doesn't belong there.
- Everything is drawn where the game's picture has it. `shift` then moves the whole head to the middle of the glass:
  a robot's screen shows only part of its picture, and not its middle.
"""
from __future__ import annotations

from abc import ABC, abstractmethod
from dataclasses import dataclass
from typing import ClassVar

import numpy as np

from ..acting.vocabulary import Brow, EyePose, Head
from .game_picture import SCREEN_GAIN, read_picture
from .layer import Layer, reduced

LEFT, RIGHT = 0, 1              # the sides of the picture, not of the robot
SIDES = (LEFT, RIGHT)
Point = tuple[float, float]

GRAIN_STRENGTH = 1.7            # of the paper's grain, in steps of brightness
GRAIN_FULL_FROM = 90            # darker tones than this have less of it, and black has none


@dataclass(frozen=True)
class Look:
    """What a face should look like in one picture.

    The police robot and the soldier can't move their brows one by one: for them left_brow is what they wear on their
    heads, and right_brow is both brows.
    """

    mouth: str = "closed"
    smile: bool = True
    eyes: EyePose = EyePose("open")
    left_brow: Brow = Brow()
    right_brow: Brow = Brow()
    head: Head = Head()


def states_of_both_eyes(state: str) -> tuple[str, str]:
    """The state of the left and of the right eye: they are different when one of them winks."""
    return ("shut", "happy") if state == "wink" else (state, state)


def stacked(*layers: Layer | None) -> Layer:
    """The layers on top of each other; the first one is at the back. None is a part that isn't there."""
    result = Layer()
    for layer in layers:
        if layer is not None:
            result = layer.over(result)
    return result


class DrawnFace(ABC):
    """A face with all its parts, ready to be looked at (picture) or packed for the plugin (faces.export.drawings)."""

    who: ClassVar[str]                      # its folder in the workspace's faces
    picture_name: ClassVar[str] = "neutral"     # the game's picture that it is drawn after
    original_look: ClassVar[Look] = Look()      # how it looks there
    lean_point: ClassVar[Point]             # the head leans around this point
    wears_hat: ClassVar[bool] = False       # then left_brow is the hat, and right_brow is both brows (see Look)
    shift: ClassVar[Point] = (0, 0)         # from where the game has it to the middle of the glass
    gain: ClassVar[float] = SCREEN_GAIN     # the tones of the drawing are this much brighter than those of the file

    wall: np.ndarray        # what is behind the figure, as large as a layer
    grain: np.ndarray       # as large as the picture
    tint: np.ndarray        # the colour of the picture's grey

    def game_picture(self) -> np.ndarray:
        """The game's own picture of this face."""
        return read_picture(self.who, self.picture_name)

    @abstractmethod
    def figure(self, look: Look) -> Layer:
        """The whole figure with this look, upright and where the game has it."""

    def on_glass(self, look: Look, shift: Point) -> Layer:
        """All that is in front of the wall, leaning and moved as the look says."""
        return self.leaning(self.figure(look), look.head, shift)

    def smoke(self, look: Look, shift: Point) -> Layer | None:
        """The smoke in front of the face, if it smokes."""
        return None

    def leaning(self, figure: Layer, head: Head, shift: Point) -> Layer:
        """An upright figure or a part of it, held as the head is and moved to its place on the glass."""
        about = (self.lean_point[0] + shift[0], self.lean_point[1] + shift[1])
        return figure.turned(0, about, *shift).turned(head.lean_deg, about, head.right, head.down)

    def colours(self, brightness: np.ndarray) -> np.ndarray:
        """Red, green and blue for a brightness as it is in the file."""
        return brightness[..., None] * self.tint

    def picture(self, look: Look, shift: Point | None = None, with_smoke: bool = True) -> np.ndarray:
        """The whole picture as the robot's screen shows it: rows, columns, and red, green, blue from 0 to 255."""
        shift = self.shift if shift is None else shift
        figure = stacked(self.on_glass(look, shift), self.smoke(look, shift) if with_smoke else None)
        tones = reduced((figure.tone + self.wall * (1 - figure.cover)) / self.gain)
        tones = tones + GRAIN_STRENGTH * self.grain * (tones / GRAIN_FULL_FROM).clip(0, 1)
        return (SCREEN_GAIN * self.colours(tones)).clip(0, 255)
