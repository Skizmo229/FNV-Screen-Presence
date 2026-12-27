# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Muggy, the small coffee cup robot of Old World Blues: neurotic, built as a joke, and he knows it."""
from __future__ import annotations

from ..acting.character import Character, Listening
from ..acting.vocabulary import Brow, EyePose, Head, Mood, eye_poses
from .voices import old_world_blues_voice

EYES = eye_poses(
    left=(-22, 0),
    right=(22, 0),
    up=(-9, -56),
    down=(0, 24),
    lazy_left=(-18, 0),
    changed={"wide": EyePose("open", (0, -8))},
    far=1.35,
)

MOODS = {
    "anxious": Mood("open", Brow(3, -2), Brow(3, -2), smile=False, shake=0.5),
    "chipper": Mood("open", Brow(7), Brow(7), head=Head(0, -3, -0.6), mouth_opening=1.1),
    "joyful": Mood("happy", Brow(12, -1), Brow(12, -1), head=Head(0, -5, -0.8), mouth_opening=1.15),
    "manic": Mood("wide", Brow(17), Brow(17), head=Head(0, -5, 1), mouth_opening=1.35, shake=1.6),
    "laugh": Mood("shut", Brow(12), Brow(12), head=Head(0, -4, -1), mouth_opening=1.3, shake=2.2),
    "pleading": Mood("sad", Brow(9, -2), Brow(9, -2), smile=False, head=Head(0, 2.5, 1.6), mouth_opening=1.05),
    "agonized": Mood(
        "shut", Brow(2, -2), Brow(2, -2), smile=False, head=Head(0, -4, 1.8), mouth_opening=1.2, shake=0.8
    ),
    "sad": Mood("sad", Brow(0, -2), Brow(0, -2), smile=False, head=Head(-1, 6, 2), mouth_opening=0.85),
    "bitter": Mood("lazy", Brow(-2, 1), Brow(6), smile=False, head=Head(0, 1.5, -1.4), mouth_opening=0.95),
    "angry": Mood("stern", Brow(-5, 2), Brow(-5, 2), smile=False, head=Head(0, 2.5, 0.6), mouth_opening=1.25),
    "furious": Mood(
        "wide", Brow(-3, 2), Brow(-3, 2), smile=False, head=Head(0, -2, -1.2), mouth_opening=1.45, shake=1.8
    ),
    "disgusted": Mood("half", Brow(-4, 1), Brow(-4, 1), smile=False, head=Head(-2, -1.5, -2), mouth_opening=0.95),
    "thinking": Mood("up", Brow(6), Brow(6), smile=False, head=Head(-1.5, -2, -1), mouth_opening=0.9),
    "curious": Mood("open", Brow(0, 1), Brow(15), smile=False, head=Head(1.5, -1.5, 1.8)),
}


def _says(_speakers: frozenset[str], voice_file: str) -> bool:
    """He also speaks over the pictures of the ending, where nobody sees his screen."""
    return "endingsl" not in voice_file


MUGGY = Character(
    name="muggy",
    face_file="ScreenPresence_Muggy.dat",
    eyes=EYES,
    voice=old_world_blues_voice("nvdlc03muggyvoicesinkmale"),
    says=_says,
    moods=MOODS,
    calm_mood="anxious",
    mood_after_laugh="joyful",
    listening=Listening(
        prompt="Mugs, coffee cups, Muggy, Dr. O, Dr. Mobius, the Toaster, Securitron, House Industries.",
        lexicons=("victor", "jane", "police", "yes_man"),
        last_word_ends={"1603d_1": 5.5},
    ),
)
