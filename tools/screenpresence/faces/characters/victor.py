# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Victor, the cowboy."""
from __future__ import annotations

from ..acting.character import Character, Listening, UnscriptedLaugh
from ..acting.vocabulary import Brow, Head, Mood, eye_poses
from .voices import SECURITRON_VOICE

# The robot on the Strip that brings the player a message. The game gives it Victor's face while he speaks through it.
MESSENGER = "VMQSecuritronMessenger"

EYES = eye_poses(left=(-8, 0), right=(8, 1), up=(4, -8), down=(-3, 7), lazy_left=(-7, 0))

MOODS = {
    "friendly": Mood(),
    "happy": Mood("happy", Brow(7), Brow(7), head=Head(0, -2.5, -0.6), mouth_opening=1.1),
    "laugh": Mood("shut", Brow(9), Brow(9), head=Head(0, -4, -1.2), mouth_opening=1.3, shake=2.2),
    "amazed": Mood("wide", Brow(11), Brow(11), head=Head(0, -4.5, -0.5), mouth_opening=1.2),
    "proud": Mood("lazy", Brow(3), Brow(8, 1), head=Head(0, -3, -1.6)),
    "curious": Mood("open", Brow(-3), Brow(10, 1), head=Head(1.5, -1, 1.6)),
    "sly": Mood("lazy", Brow(-5, 1), Brow(8, 1), head=Head(1.5, 1, 1.4)),
    "fierce": Mood("wide", Brow(-2, 2), Brow(-2, 2), head=Head(0, -3, -1.4), mouth_opening=1.35, shake=0.8),
    "thinking": Mood("up", Brow(6), Brow(-3), smile=False, head=Head(-1.5, -1.5, -1.4), mouth_opening=0.85),
    "surprised": Mood("wide", Brow(12), Brow(12), smile=False, head=Head(0, -6, 0), mouth_opening=1.1),
    "worried": Mood("open", Brow(-1, -1), Brow(-1, -1), smile=False, head=Head(0, 1.5, 0.8), mouth_opening=0.9),
    "sorry": Mood("sad", Brow(-4, -2), Brow(-8, -2), smile=False, head=Head(-1, 4.5, 1.4), mouth_opening=0.8),
    "suspicious": Mood("lazy", Brow(-7, 1), Brow(7, 1), smile=False, head=Head(0, 1.5, -1.4), mouth_opening=0.9),
    "stern": Mood("stern", Brow(-5, 1), Brow(-5, 1), smile=False, head=Head(0, 1, 0.4)),
    "angry": Mood("stern", Brow(-7, 2), Brow(-7, 2), smile=False, head=Head(1, 3, 1.4), mouth_opening=1.25),
    "furious": Mood(
        "wide", Brow(-4, 2), Brow(-4, 2), smile=False, head=Head(1.5, 3.5, 1.8), mouth_opening=1.35, shake=1
    ),
}


def _says(speakers: frozenset[str], _voice_file: str) -> bool:
    """Other robots share his voice folder; the game's data names him, or the messenger he speaks through."""
    return any("Victor" in speaker or speaker == MESSENGER for speaker in speakers)


VICTOR = Character(
    name="victor",
    face_file="ScreenPresence_Victor.dat",
    eyes=EYES,
    voice=SECURITRON_VOICE,
    says=_says,
    moods=MOODS,
    calm_mood="friendly",
    words_timed_by_sounds=False,
    holds_glides=False,
    listening=Listening(
        prompt="Howdy, cowpoke, Goodsprings, Mr. House, New Vegas, the Strip.",
        laughs={"1650f9_1": UnscriptedLaugh(2, "hahaha")},
    ),
)
