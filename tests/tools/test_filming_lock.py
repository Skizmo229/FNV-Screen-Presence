# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The lock of keyboard and mouse: which keys pass, what is a way out, when it opens, and what the filming learns.

Nothing is locked here: Windows, the sign and the clock are made up.
"""
from __future__ import annotations

import ctypes
import tempfile
import types
import unittest
from collections.abc import Callable
from pathlib import Path
from unittest import mock

from screenpresence.filming import folders, input_hooks, input_lock, lock_signals, session, shared_game
from screenpresence.filming.input_hooks import HooksRefused
from screenpresence.filming.input_lock import GAME_COMES_WITHIN_S, Reason, Situation, reason_to_open
from screenpresence.filming.key_gate import DELETE, END, ESC, ESCAPES_NEEDED, LEFT_BUTTON, KeyGate
from screenpresence.filming.lock_signals import LockFailed, OwnerStopped, Signal
from screenpresence.packaging import NotReady

LEFT_SHIFT, LEFT_CTRL, RIGHT_CTRL, LEFT_ALT = 0xA0, 0xA2, 0xA3, 0xA4
LETTER = 0x41
COUNTDOWN_S = 15.0
LONGEST_S = 600.0
MOUSE_MOVES = 0x0200
KEY_UP = 0x0101


def use_empty_folder(test: unittest.TestCase) -> None:
    """The signals go into a folder of the test's own."""
    folder = tempfile.TemporaryDirectory()
    test.addCleanup(folder.cleanup)
    patch = mock.patch.object(folders, "control", lambda: Path(folder.name))
    patch.start()
    test.addCleanup(patch.stop)


class Clock:
    """A clock that is set by hand."""

    def __init__(self) -> None:
        self.now = 100.0

    def __call__(self) -> float:
        return self.now


class Gate(unittest.TestCase):
    """key_gate.py."""

    def setUp(self) -> None:
        """A gate that has just closed."""
        self.clock = Clock()
        self.gate = self.closed_gate()

    def closed_gate(self) -> KeyGate:
        """A gate that is closed."""
        gate = KeyGate(self.clock)
        gate.close()
        return gate

    def press(self, *codes: int) -> None:
        """Presses keys one after the other, and lets go of them."""
        for code in codes:
            self.gate.key(code, True)
        for code in reversed(codes):
            self.gate.key(code, False)

    def test_nothing_passes(self) -> None:
        """Neither a key nor its release, and no button."""
        self.assertTrue(self.gate.key(LETTER, True))
        self.assertTrue(self.gate.key(LETTER, False))
        self.assertTrue(self.gate.button(LEFT_BUTTON, True))
        self.assertTrue(self.gate.button(LEFT_BUTTON, False))
        self.assertFalse(self.gate.owner_asked)

    def test_a_key_that_was_held_is_let_go(self) -> None:
        """It went down before the gate closed: Windows has to hear that it is up."""
        self.assertFalse(self.gate.key(LETTER, False))
        self.assertFalse(self.gate.button(LEFT_BUTTON, False))

    def test_a_key_that_is_held_while_it_closes(self) -> None:
        """Windows repeats it: the repetitions don't pass, but its end does."""
        gate = KeyGate(self.clock)
        self.assertFalse(gate.key(LETTER, True))
        gate.close()
        self.assertTrue(gate.key(LETTER, True))
        self.assertFalse(gate.key(LETTER, False))
        self.assertTrue(gate.key(LETTER, True))
        self.assertTrue(gate.key(LETTER, False))

    def test_an_open_gate(self) -> None:
        """Everything passes, but a way out counts already."""
        self.gate = KeyGate(self.clock)
        self.assertFalse(self.gate.button(LEFT_BUTTON, True))
        self.assertFalse(self.gate.button(LEFT_BUTTON, False))
        for _ in range(3):
            self.assertFalse(self.gate.owner_asked)
            self.assertFalse(self.gate.key(ESC, True))
            self.assertFalse(self.gate.key(ESC, False))
        self.assertTrue(self.gate.owner_asked)

    def test_escapes_before_and_after_it_closes(self) -> None:
        """They count together."""
        self.gate = KeyGate(self.clock)
        self.press(ESC)
        self.press(ESC)
        self.gate.close()
        self.press(ESC)
        self.assertTrue(self.gate.owner_asked)

    def test_escape_three_times(self) -> None:
        """Within three seconds."""
        self.press(ESC)
        self.clock.now += 1.4
        self.press(ESC)
        self.assertFalse(self.gate.owner_asked)
        self.clock.now += 1.4
        self.press(ESC)
        self.assertTrue(self.gate.owner_asked)

    def test_slow_escapes_do_not_count(self) -> None:
        """Each one is forgotten after three seconds."""
        for _ in range(6):
            self.press(ESC)
            self.clock.now += 1.6
        self.assertFalse(self.gate.owner_asked)

    def test_a_held_escape_counts_once(self) -> None:
        """Windows repeats it."""
        for _ in range(20):
            self.gate.key(ESC, True)
            self.clock.now += 0.03
        self.assertFalse(self.gate.owner_asked)

    def test_the_combinations(self) -> None:
        """With either Ctrl key."""
        for keys in ((LEFT_CTRL, LEFT_SHIFT, END), (RIGHT_CTRL, LEFT_SHIFT, ESC), (LEFT_CTRL, LEFT_ALT, DELETE)):
            with self.subTest(keys=keys):
                self.gate = self.closed_gate()
                self.press(*keys)
                self.assertTrue(self.gate.owner_asked)

    def test_parts_of_the_combinations(self) -> None:
        """They are only keys."""
        for keys in ((LEFT_CTRL, END), (LEFT_SHIFT, END), (LEFT_ALT, DELETE), (LEFT_CTRL, DELETE), (LEFT_CTRL, ESC)):
            with self.subTest(keys=keys):
                self.gate = self.closed_gate()
                self.press(*keys)
                self.assertFalse(self.gate.owner_asked)


class Hooks(unittest.TestCase):
    """What input_hooks.py makes of Windows' events. The functions are called by hand, no hook is set."""

    NOBODY_GETS_IT = 1
    PASSED_ON = 0

    def setUp(self) -> None:
        """Hooks that aren't set, with a closed gate, and nobody behind them."""
        self.hooks = input_hooks.InputHooks()
        self.hooks.gate.close()
        others = types.SimpleNamespace(CallNextHookEx=lambda *_: self.PASSED_ON)
        patch = mock.patch.object(input_hooks, "user32", others)
        patch.start()
        self.addCleanup(patch.stop)

    def key(self, message: int, flags: int = 0, code: int = LETTER) -> int:
        """Windows reports a key."""
        event = input_hooks.KeyboardEvent(code, 0, flags, 0, None)
        return self.hooks._on_key(input_hooks.HC_ACTION, message, ctypes.addressof(event))

    def mouse(self, message: int, flags: int = 0) -> int:
        """Windows reports something about the mouse."""
        event = input_hooks.MouseEvent()
        event.flags = flags
        return self.hooks._on_mouse(input_hooks.HC_ACTION, message, ctypes.addressof(event))

    def test_keys_and_mouse(self) -> None:
        """Also a movement, which has no button."""
        self.assertEqual(self.key(input_hooks.WM_KEYDOWN), self.NOBODY_GETS_IT)
        self.assertEqual(self.mouse(MOUSE_MOVES), self.NOBODY_GETS_IT)
        self.assertEqual(self.mouse(next(iter(input_hooks.MOUSE_BUTTONS))), self.NOBODY_GETS_IT)

    def test_what_a_program_makes_passes(self) -> None:
        """Only people are kept away."""
        self.assertEqual(self.key(input_hooks.WM_KEYDOWN, input_hooks.MADE_BY_PROGRAM_KEY), self.PASSED_ON)
        self.assertEqual(self.mouse(MOUSE_MOVES, input_hooks.MADE_BY_PROGRAM_MOUSE), self.PASSED_ON)

    def test_escape_from_a_distance(self) -> None:
        """TeamViewer and its like make up the keys of whoever sits elsewhere: they pass, and still stop the filming."""
        for _ in range(ESCAPES_NEEDED):
            self.assertFalse(self.hooks.gate.owner_asked)
            for message in (input_hooks.WM_KEYDOWN, KEY_UP):
                passed = self.key(message, input_hooks.MADE_BY_PROGRAM_KEY, ESC)
                self.assertEqual(passed, self.PASSED_ON)
        self.assertTrue(self.hooks.gate.owner_asked)

    def test_during_the_countdown(self) -> None:
        """Everything passes."""
        self.hooks = input_hooks.InputHooks()
        self.assertEqual(self.key(input_hooks.WM_KEYDOWN), self.PASSED_ON)
        self.assertEqual(self.mouse(MOUSE_MOVES), self.PASSED_ON)
        self.assertEqual(self.mouse(next(iter(input_hooks.MOUSE_BUTTONS))), self.PASSED_ON)


class RefusedHooks(unittest.TestCase):
    """Windows doesn't set them, at once or later. No real hook is asked for."""

    def hooks(self, *answers: list[int] | OSError) -> input_hooks.InputHooks:
        """Hooks for which Windows has these answers, one after the other."""
        hooks = input_hooks.InputHooks()
        self.addCleanup(hooks.let_go)
        no_windows = types.SimpleNamespace(
            MsgWaitForMultipleObjects=lambda *_: None, PeekMessageW=lambda *_: 0, UnhookWindowsHookEx=lambda _: None
        )
        for patch in (
            mock.patch.object(hooks, "_set", side_effect=answers),
            mock.patch.object(input_hooks, "user32", no_windows),
            mock.patch.object(input_hooks, "SET_ANEW_EVERY_S", 0.0),
        ):
            patch.start()
            self.addCleanup(patch.stop)
        return hooks

    def test_at_once(self) -> None:
        """Then there is nothing to begin with."""
        with self.assertRaisesRegex(HooksRefused, "refused the hooks: not allowed"):
            self.hooks(OSError("not allowed")).watch()

    def test_later(self) -> None:
        """It is noticed at the next look."""
        hooks = self.hooks([1, 2], OSError("not any more"))
        try:
            hooks.watch()
        except HooksRefused:                # it may already have happened
            pass
        hooks._thread.join(5)
        with self.assertRaisesRegex(HooksRefused, "not any more"):
            hooks.check()


class Opening(unittest.TestCase):
    """When input_lock.py opens."""

    def reason(self, closed_for_s: float = 10.0, **changes: bool) -> Reason | None:
        """Why it opens in a situation; without changes the game runs and nobody has asked for anything."""
        values = {"owner_asked": False, "filming_over": False, "game_seen": True, "game_runs": True} | changes
        return reason_to_open(Situation(closed_for_s, **values), LONGEST_S)

    def test_it_stays_closed(self) -> None:
        """While the game is filmed, and while it is still starting."""
        self.assertIsNone(self.reason())
        self.assertIsNone(self.reason(game_seen=False, game_runs=False))

    def test_it_opens(self) -> None:
        """For each of the reasons."""
        self.assertIs(self.reason(owner_asked=True), Reason.OWNER_ASKED)
        self.assertIs(self.reason(filming_over=True), Reason.FILMING_OVER)
        self.assertIs(self.reason(game_runs=False), Reason.GAME_ENDED)
        self.assertIs(self.reason(LONGEST_S + 1), Reason.TOO_LONG)
        late = GAME_COMES_WITHIN_S + 1
        self.assertIs(self.reason(late, game_seen=False, game_runs=False), Reason.GAME_NEVER_CAME)

    def test_during_the_countdown(self) -> None:
        """Only the owner and the filming itself can end it then."""
        waiting = {"game_seen": False, "game_runs": False}
        self.assertIsNone(self.reason(-10, **waiting))
        self.assertIs(self.reason(-10, **waiting, owner_asked=True), Reason.OWNER_ASKED)
        self.assertIs(self.reason(-10, **waiting, filming_over=True), Reason.FILMING_OVER)


class MadeUpHooks:
    """In place of InputHooks: only the gate is real."""

    def __init__(self) -> None:
        self.gate = KeyGate()
        self.problem: str | None = None

    def watch(self) -> None:
        """Like the real one."""
        self.check()

    def check(self) -> None:
        """Like the real one."""
        if self.problem:
            raise HooksRefused(self.problem)

    def let_go(self) -> None:
        """Nothing to do."""


class MadeUpSign:
    """In place of Sign: goes through the time as fast as it can, and lets things happen at their second."""

    def __init__(self, clock: Clock, events: dict[float, Callable[[], None]]) -> None:
        self.texts: list[str] = []
        self.is_open = True
        self._clock = clock
        self._begin = clock.now
        self._events = dict(events)
        self._next: tuple[int, Callable[[], None]] | None = None

    def say(self, text: str) -> None:
        """Keeps the text."""
        self.texts.append(text)

    def call_later(self, milliseconds: int, function: Callable[[], None]) -> None:
        """Keeps the function."""
        self._next = milliseconds, function

    def close(self) -> None:
        """No sign any more."""
        self.is_open = False

    def stay(self) -> None:
        """Until it is closed."""
        while self.is_open:
            milliseconds, function = self._next
            self._clock.now += milliseconds / 1000
            for second in [second for second in self._events if self._clock.now - self._begin >= second]:
                self._events.pop(second)()
            function()


class Course(unittest.TestCase):
    """input_lock.py from the countdown to the end."""

    def setUp(self) -> None:
        """Windows, in which the game comes after the countdown."""
        use_empty_folder(self)
        self.clock = Clock()
        self.hooks = MadeUpHooks()
        self.way_out_is_shown = False
        self.game = 0
        for patch in (
            mock.patch.object(input_lock, "time", types.SimpleNamespace(monotonic=self.clock)),
            mock.patch.object(input_lock, "InputHooks", lambda: self.hooks),
            mock.patch.object(input_lock, "owner_shows_way_out", lambda: self.way_out_is_shown),
            mock.patch.object(input_lock.windows, "process_named", lambda _: self.game),
            mock.patch.object(input_lock.windows, "use_real_pixels"),
        ):
            patch.start()
            self.addCleanup(patch.stop)

    def run_lock(self, events: dict[float, Callable[[], None]]) -> float:
        """Runs it with things that happen at a second; how long it was there."""
        self.sign = MadeUpSign(self.clock, events)
        begin = self.clock.now
        with mock.patch.object(input_lock, "Sign", lambda: self.sign):
            input_lock.main([str(COUNTDOWN_S), str(LONGEST_S)])
        self.assertFalse(lock_signals.is_set(Signal.LOCKED))
        return self.clock.now - begin

    def was_locked(self) -> bool:
        """Whether the gate was ever closed."""
        return self.hooks.gate.is_closed

    def press_escape(self) -> None:
        """Three times."""
        for _ in range(3):
            self.hooks.gate.key(ESC, True)
            self.hooks.gate.key(ESC, False)

    def show_way_out(self) -> None:
        """The Task Manager, for example."""
        self.way_out_is_shown = True

    def start_game(self) -> None:
        """The game runs."""
        self.game = 1

    def test_ways_out_during_the_countdown(self) -> None:
        """Nothing is ever locked, and the filming learns who has stopped it."""
        for way_out in (self.press_escape, self.show_way_out):
            with self.subTest(way_out=way_out.__name__):
                lock_signals.clear(*Signal)
                self.hooks = MadeUpHooks()
                self.way_out_is_shown = False
                self.assertLess(self.run_lock({5: way_out}), 6)
                self.assertFalse(self.was_locked())
                with self.assertRaises(OwnerStopped):
                    lock_signals.stop_if_needed()

    def test_way_out_while_it_is_locked(self) -> None:
        """It opens at once."""
        lasted_s = self.run_lock({20: self.start_game, 50: self.press_escape})
        self.assertAlmostEqual(lasted_s, 50, delta=0.5)
        self.assertTrue(self.was_locked())
        self.assertTrue(lock_signals.is_set(Signal.OWNER_STOPPED))

    def test_the_filming_is_over(self) -> None:
        """Nobody has stopped it."""
        self.run_lock({20: self.start_game, 60: lambda: lock_signals.give(Signal.OPEN_LOCK)})
        self.assertTrue(self.was_locked())
        lock_signals.stop_if_needed()

    def test_refused_hooks(self) -> None:
        """At once, there is not even a sign; later, it goes away. The filming learns why."""
        def refuse() -> None:
            self.hooks.problem = "not allowed"

        for events, texts in (({}, False), ({5: refuse}, True), ({20: refuse}, True)):
            with self.subTest(seconds=list(events)):
                lock_signals.clear(*Signal)
                self.hooks = MadeUpHooks()
                if not events:
                    refuse()
                with self.assertRaises(HooksRefused):
                    self.run_lock(events)
                self.assertEqual(bool(self.sign.texts), texts)
                with self.assertRaisesRegex(LockFailed, "can't be locked: not allowed"):
                    lock_signals.stop_if_needed()


class WaitingForTheLock(unittest.TestCase):
    """What session.start() learns while the countdown runs."""

    def setUp(self) -> None:
        """No signal yet, and a clock that goes on when somebody waits."""
        use_empty_folder(self)
        clock = Clock()
        self.when_waiting: Callable[[], None] = lambda: None

        def sleep(seconds: float) -> None:
            clock.now += seconds
            self.when_waiting()

        for patch in (
            mock.patch.object(session, "time", types.SimpleNamespace(monotonic=clock, sleep=sleep)),
            mock.patch.object(session, "report"),
        ):
            patch.start()
            self.addCleanup(patch.stop)

    def test_locked(self) -> None:
        """Then it goes on."""
        self.when_waiting = lambda: lock_signals.give(Signal.LOCKED)
        session._wait_for_lock()

    def test_stopped_or_failed(self) -> None:
        """It learns which of the two."""
        for signal, problem in ((Signal.OWNER_STOPPED, OwnerStopped), (Signal.LOCK_FAILED, LockFailed)):
            with self.subTest(signal=signal):
                lock_signals.clear(*Signal)
                self.when_waiting = lambda signal=signal: lock_signals.give(signal, "why")
                with self.assertRaises(problem):
                    session._wait_for_lock()

    def test_no_answer(self) -> None:
        """It doesn't wait for ever."""
        with self.assertRaisesRegex(RuntimeError, "could not be locked"):
            session._wait_for_lock()


class SharedGame(unittest.TestCase):
    """shared_game.py: only what was claimed is given back."""

    def setUp(self) -> None:
        """Two commands that are only noted."""
        use_empty_folder(self)
        self.commands: list[str] = []
        self.answer = 0                     # of the command that asks for the game
        self.running: list[str] = []

        def run(command: list[str], **_: object) -> types.SimpleNamespace:
            self.commands.append(command[0])
            return types.SimpleNamespace(returncode=self.answer, stdout="the others")

        for patch in (
            mock.patch.object(shared_game, "subprocess", types.SimpleNamespace(run=run)),
            mock.patch.object(shared_game.mod_organizer, "running_programs", lambda: self.running),
            mock.patch.object(shared_game.settings, "claim_command", lambda: ["claim"]),
            mock.patch.object(shared_game.settings, "release_command", lambda: ["release"]),
        ):
            patch.start()
            self.addCleanup(patch.stop)

    def test_claimed_and_given_back_once(self) -> None:
        """A second "stop" does nothing."""
        shared_game.claim()
        shared_game.give_back()
        shared_game.give_back()
        self.assertEqual(self.commands, ["claim", "release"])

    def test_not_claimed(self) -> None:
        """Because nobody has asked, because others have it, or because the game is running."""
        shared_game.give_back()
        self.assertEqual(self.commands, [])
        self.answer = 1
        with self.assertRaisesRegex(NotReady, "the others"):
            shared_game.claim()
        shared_game.give_back()
        self.assertEqual(self.commands, ["claim"])
        self.running = ["FalloutNV.exe"]
        with self.assertRaisesRegex(NotReady, "FalloutNV.exe is running"):
            shared_game.claim()
        shared_game.give_back()
        self.assertEqual(self.commands, ["claim"])

    def test_given_back_after_a_problem(self) -> None:
        """to_ourselves() gives it back in any case."""
        with self.assertRaises(ValueError):
            with shared_game.to_ourselves():
                raise ValueError
        self.assertEqual(self.commands, ["claim", "release"])


if __name__ == "__main__":
    unittest.main()
