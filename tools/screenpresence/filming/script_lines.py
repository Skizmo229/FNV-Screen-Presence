# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Lines of the game's script language that the filming needs again and again.

A script for the game is a list of lines (game_link.py sends it). Its variables are declared with "ref <name>", and
those lines may stand anywhere: they are moved to the top before the script is sent. What has to outlive one script is
kept in variables on the player: the filming (here) and the helper mod (game_scripts/) talk through them. A name that
begins with "*_" is never saved with the game, and stays when a save is loaded.
"""
from __future__ import annotations

from collections.abc import Sequence
from enum import StrEnum
from typing import NamedTuple

from .cameras import Point, View


class Variable(StrEnum):
    """The variables on the player. game_scripts/ScreenPresenceFilming/Start.gek lists them too."""

    DONE = "*_SPTDone"                  # the number of the last script that has been carried out
    CAMERA_ON = "*_SPTOn"               # 1: the camera is ours
    CAMERA_START = "*_SPTA"             # the six numbers of a View
    CAMERA_END = "*_SPTB"
    CAMERA_SECONDS = "*_SPTLen"         # how long it takes from start to end; 0: it stays at the start
    CAMERA_TIME = "*_SPTT"              # how long it has been moving
    WAY = "*_SPTK"                      # with 0 to 5 behind it: one of the six numbers, for every view of the way
    WAY_LENGTH = "*_SPTKeys"            # how many views the way has; 0: no way, only start and end
    WAY_STEP = "*_SPTStep"              # seconds from one view to the next
    FOOTSTEPS = "*_SPTFoot"             # when a foot comes down
    FOOTSTEP_COUNT = "*_SPTFootN"
    NEXT_FOOTSTEP = "*_SPTFootI"
    FOOTSTEP_SOUNDS = "*_SPTFootS"      # left and right
    GUEST = "*_SPTNew"                  # a robot that a check has put somewhere


class GameForm(NamedTuple):
    """Something of the game: its form id, and its plugin file if it can't be named by the id alone.

    That is so for a plugin whose place in the load order isn't known, and for things that the game only knows while
    their room is loaded: a script that names such a thing in quotes doesn't compile, but GetFormFromMod finds it.
    """

    form_id: str
    plugin: str | None = None


def set_number(variable: str, value: str | float, index: int = 0) -> str:
    """Sets a number on the player."""
    return f'AuxVarSetFlt "{variable}" {value} {index} PlayerRef'


def keep_form(variable: str, name: str, index: int = 0) -> str:
    """Keeps what a script's variable holds in one on the player."""
    return f'AuxVarSetRef "{variable}" {name} {index} PlayerRef'


def set_view(variable: Variable, view: View) -> list[str]:
    """Hands over a view."""
    return [set_number(variable, f"{value:.3f}", index) for index, value in enumerate(view)]


def set_form(name: str, form: GameForm) -> str:
    """Gives a script's variable something of the game."""
    if form.plugin:
        return f'set {name} to GetFormFromMod "{form.plugin}" "{form.form_id}"'
    return f'set {name} to "{form.form_id}"'


def declare(*names: str) -> list[str]:
    """Declares variables that hold something of the game."""
    return [f"ref {name}" for name in names]


def stand_still(name: str) -> list[str]:
    """Somebody stays where they are and fights nobody."""
    return [f"{name}.SetRestrained 1", f"{name}.SetCombatDisabled 1"]


def stand_at(name: str, place: Point, heading: float) -> list[str]:
    """Puts somebody somewhere, and they stay there."""
    return stand_still(name) + [
        f"{name}.SetPos X {place.x:.0f}",
        f"{name}.SetPos Y {place.y:.0f}",
        f"{name}.SetPos Z {place.z:.0f}",
        f"{name}.SetAngle Z {heading:.0f}",
    ]


def switch_off(things: Sequence[GameForm]) -> list[str]:
    """Takes things out of the picture, for example a lamp. Only once their room is loaded."""
    if not things:
        return []
    lines = declare("rOther")
    for thing in things:
        lines += [set_form("rOther", thing), "rOther.Disable"]
    return lines


def play_voice(name: str, file: str) -> str:
    """Somebody says a line: their recording is played at the place where they are."""
    return f'{name}.PlaySound3DFromPath "{file}" 0 1'


# ---------------------------------------------------------------- the camera

LET_GO_OF_CAMERA = [set_number(Variable.CAMERA_ON, 0)]


def hold_camera() -> list[str]:
    """The camera is ours, and stays where it starts."""
    return [
        set_number(Variable.CAMERA_SECONDS, 0), set_number(Variable.CAMERA_TIME, 0), set_number(Variable.CAMERA_ON, 1),
    ]


def move_camera(seconds: float) -> list[str]:
    """The camera sets out, and arrives after so many seconds."""
    return [set_number(Variable.CAMERA_SECONDS, f"{seconds:.2f}")]


# ---------------------------------------------------------------- the game as it has to be while it is filmed

KEYS_AND_BUTTONS = (*range(1, 212), *range(256, 266))       # numbers of the keyboard's keys and the mouse's buttons

# No key does anything in the game; no display; no music and no radio. Once per start of the game.
QUIET_GAME = [
    *[f"DisableKey {key}" for key in KEYS_AND_BUTTONS],
    "con_ToggleMenus",
    "SetGameVolume 4 0",
    "SetGameVolume 5 0",
]

# First person without hands and weapon; nobody notices the player and nothing hurts them. After every load.
UNSEEN_PLAYER = [
    "if IsPC1stPerson == 0",
    "\tToggleFirstPerson 1",
    "endif",
    "Player.SetWeaponOut 0",
    "Player.SetActorAlpha 0",
    "DisablePlayerControls 0 0 1 1 0 0 0",
    "Player.ForceActorDetectionValue -100",
    "if eval (GetDebugModeState 0) == 0",
    '\tConsole "tgm"',
    "endif",
    "Player.SetGhost 1",
]
