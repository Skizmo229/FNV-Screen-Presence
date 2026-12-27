# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The damaged Securitrons of Old World Blues, whose screen shows "no signal". They have no recordings and no face."""
from __future__ import annotations

from ..acting.character import Character
from .berserk import EYES

NO_SIGNAL = Character(
    name="no_signal",
    face_file="ScreenPresence_Null.dat",
    eyes=EYES,      # none of them is drawn, but the file has a place for each
    has_words=False,
    workspace_name="broken",
)
