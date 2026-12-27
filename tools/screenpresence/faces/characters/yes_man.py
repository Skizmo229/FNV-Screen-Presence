# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Yes Man, who nearly always smiles, whatever he has to say. What he thinks of it shows in his eyes and brows."""
from __future__ import annotations

from ..acting.character import Character, Listening
from ..acting.vocabulary import Brow, EyePose, Head, Mood, eye_poses
from .voices import base_game_voice

EYES = eye_poses(
    left=(-30, -4),
    right=(30, -4),
    up=(8, -60),
    down=(0, 22),
    lazy_left=(-28, 0),
    changed={"wide": EyePose("open", (0, -28))},    # he stares, his pupils in the middle of his eyes
    far=1.35,
)

MOODS = {
    "cheerful": Mood(),
    "happy": Mood("happy", Brow(9), Brow(9), head=Head(0, -3, -0.6), mouth_opening=1.1),
    "thrilled": Mood("open", Brow(17), Brow(17), head=Head(0, -5.5, -0.5), mouth_opening=1.25),
    "laugh": Mood("shut", Brow(13), Brow(13), head=Head(0, -5, -1.2), mouth_opening=1.3, shake=2.4),
    "proud": Mood("lazy", Brow(9), Brow(9), head=Head(0, -4.5, -1.6)),
    "curious": Mood("open", Brow(1), Brow(15), head=Head(2, -1.5, 2.2)),
    "sly": Mood("lazy", Brow(-2, 1), Brow(12), head=Head(2, 1.5, 1.8)),
    "wicked": Mood("stern", Brow(-4, 2), Brow(-4, 2), head=Head(0, 3, 0.6), mouth_opening=1.2),
    "nervous": Mood("wide", Brow(4, -2), Brow(4, -2), head=Head(0, 1.5, 1), mouth_opening=0.95, shake=0.5),
    "thinking": Mood("up", Brow(8), Brow(0), smile=False, head=Head(-2, -2, -1.6), mouth_opening=0.85),
    "surprised": Mood("wide", Brow(19), Brow(19), smile=False, head=Head(0, -7, 0), mouth_opening=1.1),
    "worried": Mood("open", Brow(3, -2), Brow(3, -2), smile=False, head=Head(0, 1.5, 1), mouth_opening=0.9),
    "sorry": Mood("sad", Brow(-1, -2), Brow(-1, -2), smile=False, head=Head(-1.5, 5.5, 1.8), mouth_opening=0.8),
}

# The mod Better Brotherhood plays two of his recordings once more, as voice files of its own. So that his lips move in
# those as well: {the mod's voice file: the same recording in the game}.
ALIASES = {
    "vmqtops_vmqtopsvmqtopsyesm_00015685_1": "vmqtops_vmqtopsvmqtopsyesm_00157c29_1",
    "vmqtops_vmqtopsvmqtopsyesm_00015685_2": "vmqtops_vmqtopsvmqtopsyesm_00157c29_3",
}

YES_MAN = Character(
    name="yes_man",
    face_file="ScreenPresence_YesMan.dat",
    eyes=EYES,
    voice=base_game_voice("robotyesman"),
    spoken_as={"235%": "two hundred thirty-five percent"},
    aliases=ALIASES,
    moods=MOODS,
    calm_mood="cheerful",
    holds_glides=False,
    listening=Listening(
        prompt="Yes Man, Mr. House, Benny, the Platinum Chip, the Lucky 38, Securitrons, New Vegas, "
               "Caesar's Legion, NCR, Hoover Dam, neuro-computational matrix.",
        lexicons=("victor", "jane", "police"),
    ),
)
