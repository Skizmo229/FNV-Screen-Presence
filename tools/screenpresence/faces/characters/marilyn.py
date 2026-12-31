# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Marilyn, who should have received the guests of the Lucky 38 together with Jane.

The game has her and never switches her on. The mod "Marilyn Vanilla Restoration - Improved" does, and gives her a
voice; these are the lines that she can say. "Trooper's Uncut Merge" brings her back as well. She says nearly the same
there, in recordings of its own that have the same rhythm. Jane is sweet, Marilyn is knowing.
"""
from __future__ import annotations

from ..acting.character import Character, Listening
from ..acting.vocabulary import Brow, EyePose, Head, Mood, eye_poses
from .voices import voice_of_mod

EYES = eye_poses(
    left=(-9, 0),
    right=(9, 0),
    up=(6, -5),
    down=(0, 6),
    lazy_left=(-8, 0),
    changed={
        "wide": EyePose("half", (3, 2)),    # her dreamy look: half shut, a little to the side
        "sad": EyePose("sad", (0, 1)),
    },
)

# Her left brow is the one that can be seen best: the end of the other one is under her curl.
MOODS = {
    "friendly": Mood(),
    "happy": Mood("happy", Brow(5, -1), Brow(5, -1), head=Head(0, -2.5, -0.8), mouth_opening=1.1),
    "laugh": Mood("shut", Brow(7, -1), Brow(7, -1), head=Head(0, -3, -1), mouth_opening=1.2, shake=1.6),
    "amused": Mood("happy", Brow(11), Brow(1), head=Head(0, -1.5, 1.6)),
    "amazed": Mood("open", Brow(12, -1), Brow(12, -1), head=Head(0, -4.5, -0.4), mouth_opening=1.2),
    "proud": Mood("lazy", Brow(5), Brow(5), head=Head(0, -3, -1.4)),
    "curious": Mood("open", Brow(11), Brow(-1, 1), head=Head(-1.5, -0.5, -2)),
    "flirty": Mood("lazy", Brow(12, -1), Brow(0), head=Head(1.5, 1, 2.6)),
    "dreamy": Mood("wide", Brow(6, -1), Brow(6, -1), head=Head(0, -2.5, -2.4), mouth_opening=0.95),
    "thinking": Mood("up", Brow(4), Brow(-2, 1), smile=False, head=Head(-1.5, -1, -1.6), mouth_opening=0.9),
    "surprised": Mood("open", Brow(13, -1), Brow(13, -1), smile=False, head=Head(0, -5, 0), mouth_opening=1.1),
    "worried": Mood("sad", Brow(3, -2), Brow(3, -2), smile=False, head=Head(0, 1.5, 1), mouth_opening=0.95),
    "sorry": Mood("sad", Brow(-1, -2), Brow(-1, -2), smile=False, head=Head(-1, 4, 2), mouth_opening=0.85),
    "pouting": Mood("lazy", Brow(-2, -1), Brow(-2, -1), smile=False, head=Head(0, 2, -1.6)),
    "annoyed": Mood("stern", Brow(-6, 2), Brow(-5, 2), smile=False, head=Head(0, 1, -0.8), mouth_opening=1.1),
    # the dry truth after the hostess's line
    "wry": Mood("lazy", Brow(15), Brow(-4, 1), smile=False, head=Head(0.5, 0.5, 1.6), mouth_opening=0.9),
}

HER_ID = "Lucky38Marilyn"

# Her lines in Trooper's Uncut Merge: {its voice file: the same words in the other mod}. Everything is about 0.02 s
# later there, a quarter of a drawing, so lips and moods fit both.
ALIASES = {
    "outsidebet_marilynjaneatta_0000082b_1": "vdialoguel_marilynjaneatta_00000dba_1",
    "outsidebet_marilyntopic01_00000811_1": "vdialoguel_marilyntopic01_00000dbc_1",
    "outsidebet_marilyntopic02_00000812_1": "vdialoguel_marilyntopic02_00000dbe_1",
    "outsidebet_marilyntopic02_00000812_2": "vdialoguel_marilyntopic02_00000dbe_2",
    "outsidebet_marilyntopic02_00000812_3": "vdialoguel_marilyntopic02_00000dbe_3",
    "outsidebet_marilyntopic03_00000813_1": "vdialoguel_marilyntopic03_00000dc2_1",
    "outsidebet_marilyntopic04_00000814_1": "vdialoguel_marilyntopic04_00000dc4_1",
    "outsidebet_marilyntopic05_00000815_1": "vdialoguel_marilyntopic05_00000dc6_1",
    "outsidebet_marilyntopic06_00000816_1": "vdialoguel_marilyntopic06_00000dc8_1",
    "outsidebet_marilyntopic07_00000817_1": "vdialoguel_marilyntopic07_00000dca_1",
    "outsidebet_marilyntopic08_00000818_1": "vdialoguel_marilyntopic08_00000dcc_1",
    "outsidebet_marilyntopic09_00000819_1": "vdialoguel_marilyntopic09_00000dce_1",
    "outsidebet_marilyntopic10_0000081a_1": "vdialoguel_marilyntopic10_00000dd0_1",
    "outsidebet_marilyntopic11_0000081b_1": "vdialoguel_marilyntopic11_00000dd2_1",
}


def _is_hers(speakers: frozenset[str], voice_file: str) -> bool:
    """In the second mod other women have this voice too. In the first only she has it, and one line names nobody."""
    return HER_ID in speakers or voice_file.startswith("vdialoguel_")


MARILYN = Character(
    name="marilyn",
    face_file="ScreenPresence_Marilyn.dat",
    eyes=EYES,
    voice=voice_of_mod("marilyn_restored", "Marilyn Restored.esp", "FemaleAdult02"),
    other_voices=(
        voice_of_mod("trooper_uncut", "Trooper Uncut.esm", "FemaleAdult02", ("Trooper Uncut.bsa",), masters=6),
    ),
    says=_is_hers,
    aliases=ALIASES,
    spoken_as={"Mk I ": "Mark One "},
    moods=MOODS,
    calm_mood="friendly",
    listening=Listening(
        prompt="Marilyn, Jane, Mr. House, New Vegas, the Lucky 38, the Strip, Securitron, the Three Families.",
        lexicons=("victor", "jane"),
    ),
)
