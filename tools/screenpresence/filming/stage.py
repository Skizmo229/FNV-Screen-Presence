# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Gets a scene ready in the game: takes the player there, hands over the camera's way, puts everybody in place."""
from __future__ import annotations

import time

from .camera_ways import STEP_S
from .game_link import GameLink
from .scene import Camera, Scene
from .script_lines import (
    LET_GO_OF_CAMERA, GameForm, Variable, declare, hold_camera, keep_form, set_form, set_number, set_view,
)

LINES_IN_ONE_SCRIPT = 250           # a way has more numbers than fit into one
CLOSE_ENOUGH = 1500                 # so near to a place the player has arrived there
TRAVELS_WITHIN_S = 60
ARRIVAL_SETTLES_S = 2.5
AFTER_TRAVEL_S = 3.5                # for the finest textures, and until the game's eye is used to the light
AFTER_SET_UP_S = 1.5


def way_scripts(camera: Camera) -> list[list[str]]:
    """Hands over the camera's way, in several scripts; none if it has no way."""
    if camera.way is None:
        return []
    lines = [
        set_number(f"{Variable.WAY}{column}", f"{value:.2f}", index)
        for index, view in enumerate(camera.way.views) for column, value in enumerate(view)
    ]
    lines += [
        set_number(Variable.FOOTSTEPS, f"{time_s:.2f}", index) for index, time_s in enumerate(camera.way.step_times_s)
    ]
    return [lines[first:first + LINES_IN_ONE_SCRIPT] for first in range(0, len(lines), LINES_IN_ONE_SCRIPT)]


def _footstep_sounds(left: GameForm, right: GameForm) -> list[str]:
    """The sounds of the steps."""
    lines = declare("rLeft", "rRight") + [set_form("rLeft", left), set_form("rRight", right)]
    return lines + [keep_form(Variable.FOOTSTEP_SOUNDS, name, index) for index, name in enumerate(("rLeft", "rRight"))]


def camera_lines(camera: Camera, at_end: bool = False) -> list[str]:
    """Puts the camera where it starts, or where it ends."""
    views = camera.way.views if camera.way else ()
    steps = camera.way.step_times_s if camera.way else ()
    lines = _footstep_sounds(camera.footsteps.left, camera.footsteps.right) if steps else []
    lines += [
        set_number(Variable.WAY_LENGTH, len(views)),
        set_number(Variable.WAY_STEP, STEP_S),
        set_number(Variable.FOOTSTEP_COUNT, len(steps)),
        set_number(Variable.NEXT_FOOTSTEP, 0),
    ]
    lines += set_view(Variable.CAMERA_START, camera.end if at_end else camera.start)
    return lines + set_view(Variable.CAMERA_END, camera.end) + hold_camera()


def set_up_lines(scene: Scene, at_end: bool = False) -> list[str]:
    """Everybody in place and quiet, and the camera where it starts, or where it ends."""
    return scene.place.set_up() + camera_lines(scene.camera, at_end)


class Stage:
    """Where the player is, and how the next scene is got ready."""

    def __init__(self, link: GameLink) -> None:
        self.link = link
        self._scene: str | None = None          # the one for which everything is there

    def forget_scene(self) -> None:
        """After a save has been loaded, everything has to be set up again."""
        self._scene = None

    def go_to(self, scene: Scene, at_end: bool = False) -> None:
        """Gets a scene ready. If the player is there already, only the people and the camera are put in place again."""
        state = self.link.state()
        is_there = state is not None and state.is_near(scene.place.arrival, CLOSE_ENOUGH)
        if is_there and self._scene == scene.name:
            self.link.run(set_up_lines(scene, at_end), "everybody in place")
            time.sleep(AFTER_SET_UP_S)
            return
        self.link.run(LET_GO_OF_CAMERA, "let go of the camera")
        self.link.run(scene.place.travel(scene.hour), f"go to {scene.name}", seconds=TRAVELS_WITHIN_S)
        self.link.wait_until(
            f"the arrival at {scene.name}", TRAVELS_WITHIN_S,
            lambda now: not now.in_menu and now.is_near(scene.place.arrival, CLOSE_ENOUGH), ARRIVAL_SETTLES_S,
        )
        self._scene = scene.name
        for script in way_scripts(scene.camera):
            self.link.run(script, "the way of the camera")
        self.link.run(set_up_lines(scene, at_end), "everybody in place")
        time.sleep(AFTER_TRAVEL_S)
