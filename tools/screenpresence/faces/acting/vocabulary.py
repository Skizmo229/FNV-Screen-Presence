# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""What a face can do: its mouths, eyes, brows, moods and gestures, and the step that names one of each.

The drawings are made for these tables, the acting chooses from them, and the plugin finds a drawing by its place in
them. So their order is part of the file format (docs/FACE-FILES.md): add at the end, and tell the plugin.
"""
from __future__ import annotations

from collections.abc import Mapping
from dataclasses import dataclass
from typing import NamedTuple

STEP_SECONDS = 0.08         # one drawing lasts this long: 12.5 a second, as cartoons do
SECONDS_AFTER_LINE = 0.7    # a performance goes on this long after the recording, so that the face comes to rest

# "small" to "big" are the open mouth in four sizes; the others are the mouths of single sounds
MOUTHS = ("closed", "teeth", "ee", "ch", "n", "small", "half", "wide", "big", "oh", "ooh", "w", "r", "fv", "l", "th")
MOUTH_FORMS = ("smile", "grim")     # every mouth is drawn twice: with the corners up, and without
BROW_TURNS = range(-2, 3)           # how far a brow can be turned: -2 is sorrow, 2 is anger
LOWEST_BROW, HIGHEST_BROW = -16, 20     # the drawings leave room for brows this far down and up

GLANCES = ("left", "right", "up")   # gestures of the eyes
GESTURES = ("wink", "nod") + GLANCES    # short, on top of the mood

Gaze = tuple[float, float]


class EyePose(NamedTuple):
    """How a pair of eyes is drawn: the state of the lids, and how far to the right and down the pupils are."""

    state: str
    gaze: Gaze = (0, 0)


class Brow(NamedTuple):
    """Where a brow is: how far up, and its turn (one of BROW_TURNS)."""

    up: int = 0
    turn: int = 0


class Head(NamedTuple):
    """How a head is held: how far to the right and down in the picture, and how many degrees it leans to the right."""

    right: float = 0
    down: float = 0
    lean_deg: float = 0


@dataclass(frozen=True)
class Mood:
    """How somebody looks while he feels something."""

    eyes: str = "open"
    left_brow: Brow = Brow()
    right_brow: Brow = Brow()
    smile: bool = True
    head: Head = Head()
    mouth_opening: float = 1.0      # how far he opens his mouth, compared with the usual
    shake: float = 0                # how far his head goes up and down with every step


@dataclass(frozen=True)
class Step:
    """One drawing of a performance."""

    mouth: str = "closed"
    smile: bool = True
    eyes: str = "open"
    left_brow: Brow = Brow()
    right_brow: Brow = Brow()
    head: Head = Head()
    waits: bool = False     # his voice isn't there yet: the plugin goes on with what he did before


def eye_poses(
    *,
    left: Gaze,
    right: Gaze,
    up: Gaze,
    down: Gaze,
    lazy_left: Gaze,
    changed: Mapping[str, EyePose] | None = None,
    far: float = 1.6,
) -> dict[str, EyePose]:
    """The twenty ways a face can use its eyes, in the order that the plugin counts on.

    left ... down say where the pupils go with open eyes, lazy_left with half-closed ones. changed: poses that this face
    draws in another way. far: how many times as far as "left" its pupils can go.

    The last six are made from left and right: eyes that follow the player go there in steps, and a suspicious robot
    looks around with narrowed eyes.
    """
    poses = {
        "open": EyePose("open"),
        "half": EyePose("half"),
        "shut": EyePose("shut"),
        "left": EyePose("open", left),
        "right": EyePose("open", right),
        "up": EyePose("open", up),
        "down": EyePose("open", down),
        "wide": EyePose("open"),
        "happy": EyePose("happy"),
        "stern": EyePose("stern"),
        "sad": EyePose("sad"),
        "lazy": EyePose("lazy"),
        "lazy left": EyePose("lazy", lazy_left),
        "wink": EyePose("wink"),
        **(changed or {}),
    }
    for name, state, reach in (("half", "open", 0.5), ("far", "open", far), ("narrow", "lazy", 1.2)):
        for side in ("left", "right"):
            x, y = poses[side].gaze
            # further to a side the pupils don't go further down
            poses[f"{name} {side}"] = EyePose(state, (x * reach, y * min(reach, 1)))
    return poses
