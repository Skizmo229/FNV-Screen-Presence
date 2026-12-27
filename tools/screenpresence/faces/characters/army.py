# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The army Securitron: the soldier's face of the Mark II robots.

He shares nearly all recordings with the police robot, and with them their moods, words and sounds. Here is how each
mood looks on his own face. His own files have only the few lines that the police robot doesn't.
"""
from __future__ import annotations

from ..acting.character import Character, Listening
from ..acting.vocabulary import Brow, EyePose, Head, Mood, eye_poses
from .police import POLICE, uniformed_mood
from .voices import SECURITRON_VOICE

# Robots that can have a soldier's face: the Mark II, and the police robots that a script upgrades.
SOLDIERS = frozenset({
    "VHDSecuritronEscort",
    "VLegateCampSecuritron",        # his lines are the ones that the police robot doesn't have
    "VStreetSecuritronMk2",
    "VFSSecuritronGreeter",
})

EYES = eye_poses(
    left=(-9, 0),
    right=(9, 0),
    up=(6, -2.5),
    down=(0, 2),
    lazy_left=(-8, 0),
    changed={"wide": EyePose("wide")},
    far=1.35,
)

# the hat is his helmet; brows that aren't turned have their usual scowl
MOODS: dict[str, Mood] = {
    "official": uniformed_mood(),
    "polite": uniformed_mood("open", Brow(2), Brow(4, -1), smile=True, head=Head(0, -1.5, 0)),
    "pleased": uniformed_mood("happy", Brow(5), Brow(8, -1), smile=True, head=Head(0, -3, -1), mouth_opening=1.1),
    "warning": uniformed_mood("stern", Brow(-2), Brow(-3, 1), head=Head(0, 2.5, 0), mouth_opening=1.1),
    "stern": uniformed_mood("stern", Brow(-1), Brow(-1), head=Head(0, 1, 0)),
    "angry": uniformed_mood("stern", Brow(-4), Brow(-6, 2), head=Head(0, 4, 0), mouth_opening=1.25),
    "suspicious": uniformed_mood("lazy", Brow(-3, 1), Brow(-3), head=Head(1.5, 1, 1.6), mouth_opening=0.95),
    "scornful": uniformed_mood("lazy", Brow(3, -1), Brow(3), head=Head(0, -3.5, -1.8), mouth_opening=0.95),
    "alert": uniformed_mood("wide", Brow(11), Brow(12, -1), head=Head(0, -4.5, 0), mouth_opening=1.1),
    "analyzing": uniformed_mood("half", Brow(-2), Brow(0), head=Head(0, 1.5, 0), mouth_opening=0.9),
    "regret": uniformed_mood("sad", Brow(1, 1), Brow(0, -2), head=Head(-1, 3.5, 1.6), mouth_opening=0.9),
    "pain": uniformed_mood("shut", Brow(6, 2), Brow(-4, 2), head=Head(2.5, -4, 2.6), mouth_opening=1.2),
    "failing": uniformed_mood("half", Brow(-2, -2), Brow(-1, -2), head=Head(-2, 7, -3), mouth_opening=0.9),
}


def _says(speakers: frozenset[str], _voice_file: str) -> bool:
    """A line that one of the soldiers can say (no speaker: anyone)."""
    return not speakers or not speakers.isdisjoint(SOLDIERS)


ARMY = Character(
    name="army",
    face_file="ScreenPresence_Army.dat",
    eyes=EYES,
    voice=SECURITRON_VOICE,
    says=_says,
    spoken_as=POLICE.spoken_as,
    shares_script_of=POLICE,
    moods=MOODS,
    calm_mood="official",
    waits_smiling=False,
    holds_glides=False,
    listening=Listening(
        prompt="General, officer, New Vegas, Securitron.",
        lexicons=("victor", "jane", "police"),
    ),
)
