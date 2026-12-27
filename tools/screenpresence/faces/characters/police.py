# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The police Securitron, the face of nearly all robots on the Strip."""
from __future__ import annotations

from ..acting.character import Character, Listening
from ..acting.vocabulary import Brow, Head, Mood, eye_poses
from .voices import SECURITRON_VOICE

EYES = eye_poses(left=(-13, 1), right=(13, 1), up=(5, -3), down=(0, 7), lazy_left=(-10, 0))

# Robots with this voice that never have a police face while they talk: the one that Mr. House speaks through at Hoover
# Dam, the soldiers in the Legate's camp, and the messenger, who shows Victor.
OTHER_FACES = frozenset({"VHDSecuritronHouse", "VLegateCampSecuritron", "VMQSecuritronMessenger"})


def uniformed_mood(
    eyes: str = "open",
    hat: Brow = Brow(),
    brows: Brow = Brow(),
    *,
    smile: bool = False,
    head: Head = Head(),
    mouth_opening: float = 1.0,
) -> Mood:
    """A mood of a robot with a hat, which always moves both brows together.

    So the numbers of the left brow say how far up the hat sits and how it is turned, and those of the right one are
    for both brows. The brows of the police robot hide behind the visor until they come down.
    """
    return Mood(eyes, hat, brows, smile, head, mouth_opening)


MOODS = {
    "official": uniformed_mood(),
    "polite": uniformed_mood("open", Brow(3), smile=True, head=Head(0, -1.5, 0)),
    "pleased": uniformed_mood("happy", Brow(9), Brow(11), smile=True, head=Head(0, -3, -1), mouth_opening=1.1),
    "warning": uniformed_mood("stern", Brow(-3), Brow(-9, 1), head=Head(0, 2.5, 0), mouth_opening=1.1),
    "stern": uniformed_mood("stern", Brow(-1), head=Head(0, 1, 0)),
    "angry": uniformed_mood("stern", Brow(-5), Brow(-15, 2), head=Head(0, 4, 0), mouth_opening=1.25),
    "suspicious": uniformed_mood("lazy", Brow(-3, 1), Brow(-6, 1), head=Head(1.5, 1, 1.6), mouth_opening=0.95),
    "scornful": uniformed_mood("lazy", Brow(3, -1), head=Head(0, -3.5, -1.8), mouth_opening=0.95),
    "alert": uniformed_mood("open", Brow(16), Brow(17), head=Head(0, -4.5, 0), mouth_opening=1.1),
    "analyzing": uniformed_mood("half", Brow(-3), head=Head(0, 1.5, 0), mouth_opening=0.9),
    "regret": uniformed_mood("sad", Brow(2, 1), Brow(-11, -2), head=Head(-1, 3.5, 1.6), mouth_opening=0.9),
    "pain": uniformed_mood("shut", Brow(7, 2), Brow(-7, 2), head=Head(2.5, -4, 2.6), mouth_opening=1.2),
    "failing": uniformed_mood("half", Brow(-2, -2), Brow(-5, -2), head=Head(-2, 7, -3), mouth_opening=0.9),
}


def _says(speakers: frozenset[str], _voice_file: str) -> bool:
    """A line of this voice that isn't Victor's, and that somebody with a police face can say (no speaker: anyone)."""
    if any("Victor" in speaker for speaker in speakers):
        return False
    return not speakers or not speakers <= OTHER_FACES


POLICE = Character(
    name="police",
    face_file="ScreenPresence_Police.dat",
    eyes=EYES,
    voice=SECURITRON_VOICE,
    says=_says,
    spoken_as={"guy/gal": "guy slash gal"},     # he reads out the stroke
    moods=MOODS,
    calm_mood="official",
    waits_smiling=False,
    holds_glides=False,
    listening=Listening(
        prompt="Officer, citizen, New Vegas, the Strip, Lucky 38, the Tops, Gomorrah, Ultra-Luxe, Securitron.",
        lexicons=("victor", "jane"),
    ),
)
