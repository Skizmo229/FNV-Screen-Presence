# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Where the camera stands and where it looks, worked out from where a robot's screen is.

The camera is the player's own eye, in first person: so a view is the place of the player's feet and the angles of the
head. Directions are the game's: 0 is north, 90 is east. Lengths are in the game's units, 70 of them are a metre.
"""
from __future__ import annotations

import math
from collections.abc import Sequence
from dataclasses import dataclass
from typing import NamedTuple

EYE_HEIGHT = 118.0      # of the eye in first person, above the player's feet; measured in the game

# The middle of a Securitron's screen, seen from the place he stands on: measured in the game's model.
SCREEN_FORWARD = 33.0
SCREEN_HEIGHT = 134.8


class Point(NamedTuple):
    """A place in the game's world."""

    x: float
    y: float
    z: float


class View(NamedTuple):
    """The player's feet and where the eye looks. This is also the order in which the game gets the numbers."""

    x: float
    y: float
    z: float
    pitch: float            # positive looks down
    heading: float
    field_of_view: float


class ScreenView(NamedTuple):
    """How a screen is looked at. The lengths are for a robot of full size, and shrink with a smaller one."""

    distance: float
    side_deg: float         # so far round the screen; positive is clockwise, seen from above
    up_deg: float           # so far above its middle
    field_of_view: float
    lower: float = 0.0      # looks at a point so far below the middle: then the screen is higher in the picture


@dataclass(frozen=True)
class Screen:
    """A screen in the game: whose it is, where he stands, which way he looks and how large he is."""

    position: Point
    heading: float
    scale: float = 1.0
    forward: float = SCREEN_FORWARD
    height: float = SCREEN_HEIGHT

    def middle(self) -> Point:
        """The middle of the glass."""
        return ahead(self.position, self.heading, self.forward * self.scale, self.height * self.scale)


def ahead(place: Sequence[float], heading: float, distance: float, up: float = 0.0) -> Point:
    """The point so far away in this direction, and so far up."""
    angle = math.radians(heading)
    return Point(place[0] + distance * math.sin(angle), place[1] + distance * math.cos(angle), place[2] + up)


def aim(eye: Sequence[float], target: Sequence[float], field_of_view: float) -> View:
    """The view from an eye to a target."""
    east, north, up = (there - here for there, here in zip(target, eye))
    pitch = -math.degrees(math.atan2(up, math.hypot(east, north)))
    heading = math.degrees(math.atan2(east, north)) % 360
    return View(eye[0], eye[1], eye[2] - EYE_HEIGHT, pitch, heading, field_of_view)


def at_screen(screen: Screen, view: ScreenView) -> View:
    """The view of a screen."""
    middle = screen.middle()
    distance = view.distance * screen.scale
    level = distance * math.cos(math.radians(view.up_deg))
    up = distance * math.sin(math.radians(view.up_deg))
    eye = ahead(middle, screen.heading + view.side_deg, level, up)
    return aim(eye, Point(middle.x, middle.y, middle.z - view.lower * screen.scale), view.field_of_view)
