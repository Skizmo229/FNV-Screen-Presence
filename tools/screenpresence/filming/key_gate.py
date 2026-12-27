# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Decides which keys and mouse buttons the computer gets while it films, and notices when somebody wants it back.

It only decides; input_hooks.py catches the keys. Everything somebody would try to get out counts as asking for the
computer: Esc three times, Ctrl+Shift+End, Ctrl+Alt+Del and Ctrl+Shift+Esc.
"""
from __future__ import annotations

import time
from collections.abc import Callable

# Windows' numbers of the keys (virtual-key codes): of either side, of the left one, of the right one
SHIFT = frozenset({0x10, 0xA0, 0xA1})
CTRL = frozenset({0x11, 0xA2, 0xA3})
ALT = frozenset({0x12, 0xA4, 0xA5})
ESC = 0x1B
END = 0x23
DELETE = 0x2E
LEFT_BUTTON, RIGHT_BUTTON, MIDDLE_BUTTON, SIDE_BUTTON = 0x01, 0x02, 0x04, 0x05

ESCAPES_NEEDED = 3
ESCAPES_WITHIN_S = 3.0


class KeyGate:
    """A gate that is open until close(). owner_asked: somebody wants the computer back; that also counts before.

    Its functions return True for what the computer doesn't get. A key that was already down when the gate closed is let
    go normally, or Windows would believe that it is held for ever.
    """

    def __init__(self, clock: Callable[[], float] = time.monotonic) -> None:
        self.owner_asked = False
        self.is_closed = False
        self._clock = clock
        self._held: set[int] = set()            # keys that are down
        self._swallowed: set[int] = set()       # the ones of which the computer doesn't know that they are down
        self._escapes: list[float] = []         # when Esc was pressed

    def close(self) -> None:
        """From now on nothing passes."""
        self.is_closed = True

    def key(self, code: int, down: bool) -> bool:
        """A key goes down or up. Windows repeats "down" for one that is held."""
        repeated = down and code in self._held
        if down:
            self._held.add(code)
        else:
            self._held.discard(code)
        if down and self._is_way_out(code):
            self.owner_asked = True
        if down and code == ESC and not repeated:
            self._count_escape()
        return self.is_closed if repeated else self.button(code, down)

    def button(self, code: int, down: bool) -> bool:
        """A button of the mouse goes down or up."""
        if down:
            if self.is_closed:
                self._swallowed.add(code)
            return self.is_closed
        if code in self._swallowed:
            self._swallowed.discard(code)
            return True
        return False

    def _is_way_out(self, code: int) -> bool:
        """Whether this key, with the ones that are held, is Ctrl+Shift+End, Ctrl+Shift+Esc or Ctrl+Alt+Del."""
        if not self._held & CTRL:
            return False
        with_shift = code in (END, ESC) and bool(self._held & SHIFT)
        with_alt = code == DELETE and bool(self._held & ALT)
        return with_shift or with_alt

    def _count_escape(self) -> None:
        """Three times within three seconds is enough."""
        now = self._clock()
        self._escapes = [time_s for time_s in self._escapes if now - time_s < ESCAPES_WITHIN_S] + [now]
        if len(self._escapes) >= ESCAPES_NEEDED:
            self.owner_asked = True
