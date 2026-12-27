# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The "no signal" picture of the damaged robots."""
from __future__ import annotations

from .picture import BrokenFace, Figure


class NoSignal(BrokenFace):
    """The picture as a whole; it has no parts."""

    picture_name = "no_signal"
    where = Figure(508, 500, 385, 385)
    shift = (14, -5)            # in the middle of the glass
