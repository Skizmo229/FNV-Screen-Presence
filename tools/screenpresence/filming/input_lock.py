# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Keeps keyboard and mouse away from the game while it films: a program of its own, which session.py starts.

    python -m screenpresence.filming.input_lock <seconds until it locks> <seconds it may last at most>

session.py also takes back the signals of the last time (lock_signals.py) before. If it was done here, a signal to end
that comes while this program is still starting would be lost.

Nobody must ever be locked out of their own computer:

- A sign beside the game says how to get out, before the lock closes and as long as it is closed. It is never in a
  recording, which takes only the game's own picture. The game has to run in a window: in full screen it covers the
  sign.
- Everything somebody would try opens the lock at once and stops the filming: Esc three times, Ctrl+Shift+End,
  Ctrl+Alt+Del, Ctrl+Shift+Esc, or the Task Manager in front. It counts from the moment the sign appears: before the end
  of the countdown, nothing is ever locked then.
- It also opens by itself: when the filming is over, when the game is gone or never came, after the longest time, and if
  this program ends in any way.
- If Windows refuses the hooks, or anything else goes wrong, the program ends, and with it the sign. The filming learns
  why.
"""
from __future__ import annotations

import sys
import time
import tkinter
from collections.abc import Callable, Sequence
from dataclasses import dataclass
from enum import Enum, auto

from . import windows
from .input_hooks import InputHooks
from .lock_signals import Signal, clear, give, is_set

GAME = "FalloutNV.exe"
# Who has one of these in front wants the computer back: the Task Manager, and Windows' own screens.
WAYS_OUT = frozenset({"taskmgr.exe", "logonui.exe", "lockapp.exe"})
GAME_COMES_WITHIN_S = 120.0
LOOKS_FOR_GAME_EVERY_S = 3.0
LOOK_EVERY_MS = 100
COUNT_EVERY_MS = 200

BACKGROUND, LETTERS = "#101010", "#ffd28a"
FONT = ("Segoe UI", 15)
CORNER = "+12+12"
COUNTDOWN_TEXT = (
    "Filming starts in {seconds:.0f} s.\nThen keyboard and\nmouse are locked.\n\n"
    "To stop at any time:\npress Esc three times"
)
LOCKED_TEXT = (
    "FILMING\nKeyboard and mouse\nare locked.\n\nStop and unlock:\npress Esc three times\n(or Ctrl + Alt + Del)"
)


class Reason(Enum):
    """Why the lock opens."""

    GAME_ENDED = auto()
    OWNER_ASKED = auto()
    FILMING_OVER = auto()
    TOO_LONG = auto()
    GAME_NEVER_CAME = auto()


@dataclass(frozen=True)
class Situation:
    """How things are while the sign is there."""

    closed_for_s: float         # below 0 during the countdown
    owner_asked: bool
    filming_over: bool
    game_seen: bool             # it has been running at some time
    game_runs: bool


def reason_to_open(now: Situation, longest_s: float) -> Reason | None:
    """Whether the lock has to open, or not to close at all, and why."""
    if now.game_seen and not now.game_runs:
        return Reason.GAME_ENDED
    if now.owner_asked:
        return Reason.OWNER_ASKED
    if now.filming_over:
        return Reason.FILMING_OVER
    if now.closed_for_s > longest_s:
        return Reason.TOO_LONG
    if not now.game_seen and now.closed_for_s > GAME_COMES_WITHIN_S:
        return Reason.GAME_NEVER_CAME
    return None


def owner_shows_way_out() -> bool:
    """Windows shows the screen of Ctrl+Alt+Del, or the Task Manager is in front."""
    if windows.shows_its_own_screen():
        return True
    program = windows.program_of(windows.process_in_front())
    return program is not None and program.name.lower() in WAYS_OUT


class Sign:
    """The sign at the top left of the screen."""

    def __init__(self) -> None:
        self._problem: BaseException | None = None
        self._window = tkinter.Tk()
        self._window.report_callback_exception = self._fail
        self._window.overrideredirect(True)
        self._window.attributes("-topmost", True)
        self._window.configure(bg=BACKGROUND)
        self._label = tkinter.Label(
            self._window, font=FONT, fg=LETTERS, bg=BACKGROUND, justify="left", padx=18, pady=14
        )
        self._label.pack()
        self._window.geometry(CORNER)
        self._window.update()
        windows.make_untouchable(self._window.winfo_id())

    def say(self, text: str) -> None:
        """Changes what is on it."""
        self._label.configure(text=text)

    def call_later(self, milliseconds: int, function: Callable[[], None]) -> None:
        """Calls a function after some time, while stay() waits."""
        self._window.after(milliseconds, function)

    def close(self) -> None:
        """Takes the sign away: stay() returns."""
        self._window.destroy()

    def stay(self) -> None:
        """Waits until the sign is closed. What goes wrong in a function that is called meanwhile is raised here."""
        self._window.mainloop()
        if self._problem:
            raise self._problem

    def _fail(self, _kind: type[BaseException], problem: BaseException, _where: object) -> None:
        """tkinter would only print the problem, and leave the sign there for ever."""
        self._problem = problem
        self.close()


class InputLock:
    """The sign and the lock from the countdown to the end. The hooks have to watch already."""

    def __init__(self, hooks: InputHooks, sign: Sign, countdown_s: float, longest_s: float) -> None:
        self._hooks = hooks
        self._sign = sign
        self._countdown_s = countdown_s
        self._longest_s = longest_s
        self._began = time.monotonic()
        self._looked_for_game_at_s = 0.0
        self._game_seen = False
        self._game_runs = False

    def run(self) -> None:
        """Stays until it is over."""
        self._step()
        self._sign.stay()

    def _step(self) -> None:
        """Looks how things are, does what is due, and comes again."""
        self._hooks.check()
        seconds = time.monotonic() - self._began
        reason = reason_to_open(self._situation(seconds), self._longest_s)
        if reason:
            if reason is Reason.OWNER_ASKED:
                give(Signal.OWNER_STOPPED)
            self._sign.close()
        elif seconds < self._countdown_s:
            self._sign.say(COUNTDOWN_TEXT.format(seconds=self._countdown_s - seconds))
            self._sign.call_later(COUNT_EVERY_MS, self._step)
        else:
            if not self._hooks.gate.is_closed:
                self._close()
            self._sign.call_later(LOOK_EVERY_MS, self._step)

    def _close(self) -> None:
        """The countdown is over."""
        self._hooks.gate.close()
        give(Signal.LOCKED)
        self._sign.say(LOCKED_TEXT)

    def _situation(self, seconds: float) -> Situation:
        """How things are now."""
        is_due = seconds - self._looked_for_game_at_s > LOOKS_FOR_GAME_EVERY_S
        if self._hooks.gate.is_closed and is_due:           # before, the game isn't started
            self._game_runs = bool(windows.process_named(GAME))
            self._game_seen = self._game_seen or self._game_runs
            self._looked_for_game_at_s = seconds
        return Situation(
            closed_for_s=seconds - self._countdown_s,
            owner_asked=self._hooks.gate.owner_asked or owner_shows_way_out(),
            filming_over=is_set(Signal.OPEN_LOCK),
            game_seen=self._game_seen,
            game_runs=self._game_runs,
        )


def main(arguments: Sequence[str]) -> None:
    """Counts down, locks, and stays until it is over."""
    countdown_s, longest_s = map(float, arguments)
    windows.use_real_pixels()
    hooks = InputHooks()
    try:
        hooks.watch()
        InputLock(hooks, Sign(), countdown_s, longest_s).run()
    except Exception as problem:
        give(Signal.LOCK_FAILED, str(problem) or repr(problem))
        raise
    finally:
        hooks.let_go()
        clear(Signal.LOCKED)


if __name__ == "__main__":
    main(sys.argv[1:])
