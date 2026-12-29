# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The faces, one module each. Each describes a Character: its moods, its eyes, and which lines are its own.

    victor, jane, yes_man, muggy
                            each the face of one robot, or of one kind
    marilyn                 the same; the game never shows her, only mods do
    police, army            the two faces of all other Securitrons; they share most of their recordings
    berserk                 the torn face of the Securitrons gone mad in Old World Blues
    no_signal               the "no signal" picture of the damaged ones there
    voices                  where the recordings of all of them are

What is known about single lines is in data/faces/<name> (moods.txt ...) and in the workspace (sounds.json ...).
"""
from __future__ import annotations

from ..acting.character import Character
from .army import ARMY
from .berserk import BERSERK
from .jane import JANE
from .marilyn import MARILYN
from .muggy import MUGGY
from .no_signal import NO_SIGNAL
from .police import POLICE
from .victor import VICTOR
from .yes_man import YES_MAN

CHARACTERS: dict[str, Character] = {
    character.name: character for character in (VICTOR, JANE, MARILYN, POLICE, ARMY, YES_MAN, MUGGY, BERSERK, NO_SIGNAL)
}
SPEAKING = tuple(name for name, character in CHARACTERS.items() if character.voice and character.has_words)
