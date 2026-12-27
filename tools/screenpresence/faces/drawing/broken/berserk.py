# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The torn face of the robots gone mad, put together from its parts."""
from __future__ import annotations

from ...acting.vocabulary import Gaze
from ..layer import Layer
from .berserk_eye import make_eye
from .berserk_mouth import draw_mouth, make_throat
from .picture import BrokenFace, Figure


class Berserk(BrokenFace):
    """His jaw drops, and his left eye looks around; the other one is always squeezed shut."""

    picture_name = "berserk"
    where = Figure(470, 470, 400, 390)
    shift = (22, -8)            # in the middle of the glass

    def __init__(self) -> None:
        """Reads the game's picture and makes what it doesn't show."""
        super().__init__()
        self._eye = make_eye(self.small, self.tones)
        self._throat = make_throat(self.small)

    def mouth(self, name: str, smile: bool) -> Layer | None:
        """His lower face, dropped, and the dark behind it. None for the shut mouth; he doesn't smile or frown."""
        return draw_mouth(name, self.tones, self.cover, self._throat)

    def eyes(self, state: str, gaze: Gaze) -> Layer | None:
        """His left eye. None if it is as in the game's picture."""
        return self._eye.looking(state, gaze)
