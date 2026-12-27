# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Things that happen in a shot: a door, a light, a siren, an explosion, a greeting. Each is a script for the game."""
from __future__ import annotations

from dataclasses import dataclass

from .places import CAMP
from .script_lines import GameForm, declare, set_form

DOC_MITCHELLS_DOOR = GameForm("00103E69")
DOOR_OPENS = GameForm("00120FBE")               # DRSWoodOldOpen
DOOR_CLOSES = GameForm("00120FBF")              # DRSWoodOldClose
BLINDING_LIGHT = GameForm("0011E6E1")           # NVEyeAdjustISFX: the game's own effect for this moment
FIRE_WITHOUT_HARM = GameForm("00019F52")        # FakeMediumExplosion

HOUSE = GameForm("001264C5")                    # Lucky38MrHouseREF
HOUSE_DIALOGUE = GameForm("00116B58")           # VDialogueMrHouse
GREETING = GameForm("000000C8")                 # the topic that everybody greets with
BENNY_STORY = (                                 # what Mr. House can have heard about Benny: VStoryEventBenny...
    GameForm("00118AC1"), GameForm("00118AC3"), GameForm("00118ABD"), GameForm("00118AC8")
)

# A soldier's base form has this flag: he can't be killed.
INVULNERABLE = 32768


@dataclass(frozen=True)
class Cue:
    """Something that happens at a moment of a shot, counted from when the camera sets out."""

    at_s: float
    what: str
    script: list[str]


def door_opens() -> list[str]:
    """Doc Mitchell's door opens, and the sun blinds for a moment."""
    lines = declare("rDoor", "rNoise", "rLight")
    lines += [set_form("rDoor", DOC_MITCHELLS_DOOR), set_form("rNoise", DOOR_OPENS), set_form("rLight", BLINDING_LIGHT)]
    return lines + ["rDoor.PlaySound3D rNoise", "ApplyImageSpaceModifier rLight"]


def door_closes() -> list[str]:
    """Doc Mitchell's door closes."""
    lines = declare("rDoor", "rNoise")
    return lines + [set_form("rDoor", DOC_MITCHELLS_DOOR), set_form("rNoise", DOOR_CLOSES), "rDoor.PlaySound3D rNoise"]


def red_alert() -> list[str]:
    """The soldiers' screens tear and turn red, with the siren: by the game's command for faces, so nobody shoots."""
    return CAMP.declarations() + [f"SetSecuritronExpression r{letter} Infantry Alert" for letter in "ABCD"]


def explosion() -> list[str]:
    """Something blows up behind the two soldiers at the back.

    It is one of the game's fake explosions: fire, light and noise. A real one fills the whole picture and makes the
    player cry out.
    """
    lines = CAMP.declarations() + declare("rBoom") + [set_form("rBoom", FIRE_WITHOUT_HARM)]
    return lines + ["rB.PlaceAtMe rBoom 1 210 1", "rD.PlaceAtMe rBoom 1 210 1"]


def soldiers_die() -> list[str]:
    """The soldiers wince, shut their eyes, and their screens go out. The game has them marked as invulnerable."""
    lines = CAMP.declarations() + [
        "int iMarks",
        "set iMarks to rA.GetActorBaseFlagsHigh",
        f"if iMarks >= {INVULNERABLE}",
        f"\tset iMarks to iMarks - {INVULNERABLE}",
        "\trA.SetActorBaseFlagsHigh iMarks",
        "endif",
    ]
    return lines + [f"r{letter}.DamageActorValue Health 5000" for letter in "ABCD"]


def house_greets() -> list[str]:
    """Mr. House greets the player as at their very first meeting.

    The game chooses the line whose conditions fit, and lets him say all its sentences in one go, as when Victor brings
    the player to him. So the conditions are set to those of the first meeting.
    """
    lines = declare("rHouse", "rTalk") + [set_form("rHouse", HOUSE), set_form("rTalk", HOUSE_DIALOGUE)]
    lines += ['Console "ResetDialogueFlags"', 'SetVariable "FirstTalk" 0 rTalk']
    for number, event in enumerate(BENNY_STORY):
        name = f"rStory{number}"
        lines += [*declare(name), set_form(name, event), f"SetGlobalVariable {name} 0"]
    return lines + [*declare("rGreeting"), set_form("rGreeting", GREETING), "rHouse.SayTo PlayerRef rGreeting"]
