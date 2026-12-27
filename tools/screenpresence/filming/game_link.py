# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Lets the running game carry out scripts, and reads how it is.

The helper mod (game_scripts/) looks every frame for the next numbered file in <game>/ScreenPresenceFilming/live, runs
it and counts on; and ten times a second it writes a line about the game into state.txt beside that folder. So a shot
can be changed and filmed again without starting the game anew. The game keeps a script it has read under its file name:
that is why every number is used only once.
"""
from __future__ import annotations

import re
import time
from collections.abc import Callable, Sequence
from typing import NamedTuple

from . import folders, lock_signals
from .exchange import write_at_once
from .script_lines import Variable, set_number

STATE_LINE = re.compile(r"state (.+) end")
DECLARATIONS = ("ref ", "int ", "float ")
LOOK_EVERY_S = 0.01
ANSWERS_WITHIN_S = 10
CARRIED_OUT_WITHIN_S = 6
# The game can't read a longer script or line.
LONGEST_SCRIPT = 15000
LONGEST_LINE = 500


class GameState(NamedTuple):
    """How the game is, in the order in which the helper mod writes it."""

    next_script: float          # the number it is waiting for
    last_done: float            # the number of the last one that has been carried out
    in_menu: float
    in_main_menu: float
    loads: float                # how many saves have been loaded
    seconds: float              # since the game was started
    x: float                    # where the player is
    y: float
    z: float

    def is_near(self, place: Sequence[float], distance: float) -> bool:
        """Whether the player is there, more or less."""
        return max(abs(here - there) for here, there in zip((self.x, self.y, self.z), place)) < distance


def script_text(lines: Sequence[str]) -> str:
    """A script as the game wants it: all its variables are declared at the top."""
    declarations = [line for line in lines if line.startswith(DECLARATIONS)]
    if len(declarations) != len(set(declarations)):
        raise ValueError(f"a variable is declared twice: {declarations}")
    text = "\n".join(declarations + [line for line in lines if line not in declarations]) + "\n"
    if not text.isascii() or len(text) >= LONGEST_SCRIPT or max(map(len, text.split("\n"))) >= LONGEST_LINE:
        raise ValueError(f"the game can't read this script: {lines[0]} ...")
    return text


class GameLink:
    """The way to the running game."""

    def __init__(self) -> None:
        self._scripts = folders.game_scripts()
        self._state = folders.game_state()

    def forget_last_game(self) -> None:
        """Takes away what an earlier game has left, before a new one is started."""
        self._scripts.mkdir(parents=True, exist_ok=True)
        for file in self._scripts.iterdir():
            if re.fullmatch(r"\d+\.txt(\.new)?", file.name):
                file.unlink()
        self._state.unlink(missing_ok=True)

    def state(self) -> GameState | None:
        """How the game is; None while it hasn't said anything that can be read."""
        try:
            match = STATE_LINE.fullmatch(self._state.read_text(encoding="ascii", errors="replace").strip())
            numbers = [float(number) for number in match.group(1).split()] if match else []
        except (OSError, ValueError):
            return None
        return GameState(*numbers) if len(numbers) == len(GameState._fields) else None

    def wait_until(
        self, what: str, seconds: float, is_so: Callable[[GameState], bool], hold_s: float = 0.0
    ) -> GameState:
        """Waits until something is so, and has been for hold_s seconds. what: for the message if it never is."""
        end = time.monotonic() + seconds
        since: float | None = None
        while time.monotonic() < end:
            lock_signals.stop_if_needed()
            state = self.state()
            if state and is_so(state):
                since = since or time.monotonic()
                if time.monotonic() - since >= hold_s:
                    return state
            else:
                since = None
            time.sleep(LOOK_EVERY_S)
        raise RuntimeError(f"waited {seconds} s in vain for: {what} (state {self.state()})")

    def answer(self) -> GameState:
        """How the game is, as soon as it says so."""
        return self.wait_until("the game's answer", ANSWERS_WITHIN_S, lambda _: True)

    def run(
        self, lines: Sequence[str], what: str, *, ends_here: bool = False, seconds: float = CARRIED_OUT_WITHIN_S
    ) -> None:
        """Lets the game carry out a script, and returns when it has.

        what: for the message if it doesn't. ends_here: the script loads a save or ends the game, and nothing behind
        that is carried out: so the game says before it that it has done it.
        """
        number = int(self.answer().next_script)
        done = set_number(Variable.DONE, number)
        text = script_text([done, *lines] if ends_here else [*lines, done])
        file = self._scripts / f"{number}.txt"
        write_at_once(file, text.replace("\n", "\r\n"))
        try:
            self.wait_until(what, seconds, lambda state: state.last_done >= number)
        except RuntimeError as problem:
            file.unlink(missing_ok=True)        # so that a right one can take its place
            raise RuntimeError(f"the game did not carry out {file.name} ({what}): {problem}") from None
