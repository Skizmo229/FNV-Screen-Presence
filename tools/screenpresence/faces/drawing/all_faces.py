# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The table of the drawn faces, by the names of screenpresence.faces.characters."""
from __future__ import annotations

from .army.face import Army
from .broken.berserk import Berserk
from .broken.no_signal import NoSignal
from .drawn_face import DrawnFace
from .jane.face import Jane
from .marilyn.face import Marilyn
from .muggy.face import Muggy
from .police.face import Police
from .victor.face import Victor
from .yes_man.face import YesMan

FACE_CLASSES: dict[str, type[DrawnFace]] = {
    "victor": Victor,
    "jane": Jane,
    "marilyn": Marilyn,
    "police": Police,
    "army": Army,
    "yes_man": YesMan,
    "muggy": Muggy,
    "berserk": Berserk,
    "no_signal": NoSignal,
}
