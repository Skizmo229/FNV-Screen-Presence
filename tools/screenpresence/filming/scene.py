# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""A scene: a place, a time of the day and a camera. The shots of the trailer and the checks are scenes."""
from __future__ import annotations

from dataclasses import dataclass

from .camera_ways import CameraWay
from .cameras import ScreenView, View, at_screen
from .places import HOUSE_SCREEN, Place, RobotPlace
from .script_lines import GameForm

VICTORS_HOUR = 16.4             # the light at his shack is good then
HOUSES_HOUR = 17.6


@dataclass(frozen=True)
class Footsteps:
    """The sounds of the player's steps."""

    left: GameForm
    right: GameForm


ON_DIRT = Footsteps(GameForm("00020AEA"), GameForm("00020AEB"))             # FSTDirtRunL, FSTDirtRunR
ON_CONCRETE = Footsteps(GameForm("0001D8E5"), GameForm("0001D8E6"))         # FSTConcSolidRunL, FSTConcSolidRunR


@dataclass(frozen=True)
class Camera:
    """How the camera moves: from start to end, slow at both; or along a way, if there is one."""

    start: View
    end: View
    way: CameraWay | None = None
    footsteps: Footsteps = ON_DIRT                      # for a way that is walked


@dataclass(frozen=True)
class Scene:
    """What a shot and a check have in common."""

    name: str                                           # also of the recordings
    title: str
    place: Place
    camera: Camera
    hour: float | None                                  # of the game's clock; None: it doesn't matter


def standing(view: View) -> Camera:
    """A camera that doesn't move."""
    return Camera(view, view)


def gliding(place: RobotPlace, start: ScreenView, end: ScreenView) -> Camera:
    """From one view of a robot's screen to another."""
    return Camera(at_screen(place.screen, start), at_screen(place.screen, end))


def going(way: CameraWay, footsteps: Footsteps = ON_DIRT) -> Camera:
    """Along a way."""
    return Camera(View(*way.views[0]), View(*way.views[-1]), way, footsteps)


def house_view(view: ScreenView) -> View:
    """A view of Mr. House's screen."""
    return at_screen(HOUSE_SCREEN, view)
