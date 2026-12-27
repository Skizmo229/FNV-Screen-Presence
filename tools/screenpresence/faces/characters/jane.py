# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Jane, who looks after the Lucky 38's guests."""
from __future__ import annotations

from ..acting.character import Character, Listening
from ..acting.vocabulary import Brow, EyePose, Head, Mood, eye_poses
from .voices import base_game_voice

EYES = eye_poses(
    left=(-9, 0),
    right=(9, 0),
    up=(6, -4),
    down=(0, 5),
    lazy_left=(-8, 0),
    changed={
        "wide": EyePose("half", (3, 2)),    # her dreamy look: half shut, a little to the side
        "sad": EyePose("sad", (0, 1)),
    },
)

MOODS = {
    "friendly": Mood(),
    "happy": Mood("happy", Brow(5, -1), Brow(5, -1), head=Head(0, -2.5, -0.8), mouth_opening=1.1),
    "laugh": Mood("shut", Brow(6, -1), Brow(6, -1), head=Head(0, -3, -1), mouth_opening=1.2, shake=1.6),
    "amused": Mood("happy", Brow(1), Brow(8), head=Head(0, -1.5, 1.6)),
    "amazed": Mood("open", Brow(11, -1), Brow(11, -1), head=Head(0, -4.5, -0.4), mouth_opening=1.2),
    "proud": Mood("lazy", Brow(4), Brow(4), head=Head(0, -3, -1.4)),
    "curious": Mood("open", Brow(-1), Brow(10, 1), head=Head(1.5, -0.5, 2)),
    "flirty": Mood("lazy", Brow(0), Brow(9), head=Head(1.5, 1, 2.4)),
    "dreamy": Mood("wide", Brow(5, -1), Brow(5, -1), head=Head(0, -2.5, -2.4), mouth_opening=0.95),
    "thinking": Mood("up", Brow(3), Brow(-2), smile=False, head=Head(-1.5, -1, -1.6), mouth_opening=0.9),
    "surprised": Mood("open", Brow(12, -1), Brow(12, -1), smile=False, head=Head(0, -5, 0), mouth_opening=1.1),
    "worried": Mood("sad", Brow(3, -2), Brow(3, -2), smile=False, head=Head(0, 1.5, 1), mouth_opening=0.95),
    "sorry": Mood("sad", Brow(0, -2), Brow(0, -2), smile=False, head=Head(-1, 4, 2), mouth_opening=0.85),
    "pouting": Mood("lazy", Brow(-1, -1), Brow(-1, -1), smile=False, head=Head(0, 2, -1.6)),
    "annoyed": Mood("stern", Brow(-5, 2), Brow(-4, 2), smile=False, head=Head(0, 1, -0.8), mouth_opening=1.1),
}


def _says(speakers: frozenset[str], _voice_file: str) -> bool:
    """Many women of the game share her voice; the game's data says which lines are hers."""
    return "Lucky38Jane" in speakers


JANE = Character(
    name="jane",
    face_file="ScreenPresence_Jane.dat",
    eyes=EYES,
    voice=base_game_voice("femaleadult05"),
    says=_says,
    spoken_as={"Mk I ": "Mark One "},
    moods=MOODS,
    calm_mood="friendly",
    holds_glides=False,
    listening=Listening(
        prompt="Sugar, Mr. House, New Vegas, the Lucky 38, Securitron.",
        lexicons=("victor",),
    ),
)
