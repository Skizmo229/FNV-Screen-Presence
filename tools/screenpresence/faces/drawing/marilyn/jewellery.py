# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Marilyn's earrings, round and black. Each is a part by itself, so that the plugin can swing it."""
from __future__ import annotations

from ..layer import Layer
from ..shapes import ellipse
from .hair import Hanging
from .sides import AXIS_X
from .tones import INK

LEFT_X = 351.5
HOOK_Y = 538


def draw_earrings() -> tuple[Hanging, Hanging]:
    """The left one and the right one, hanging straight down."""
    return _draw_earring(LEFT_X), _draw_earring(2 * AXIS_X - LEFT_X)


def _draw_earring(x: float) -> Hanging:
    """One of them."""
    earring = Layer().area(ellipse(x, 560.5, 18.5, 22.5), INK)
    earring.area(ellipse(x, 562, 13, 17), 40, 3)
    earring.area(ellipse(x - 4, 552, 4.6, 7.4, 8), 205, 0.8)        # its shine
    return Hanging(earring, (x, HOOK_Y))
