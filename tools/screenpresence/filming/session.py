# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Starts the game for filming, and ends it: keyboard and mouse locked, OBS ready, the save loaded, the display off.

Three rules, each for a reason:

- A save is loaded before the player goes anywhere. From the main menu, the game shows a dozen message boxes of the
  add-on packs first.
- After the owner has asked for the computer, nothing pulls the game in front again.
- Only a game that start() has started is ever closed. Its process number is kept in a file, because the commands that
  film and the one that ends the game are programs of their own.
"""
from __future__ import annotations

import sys
import time
from pathlib import Path
from typing import NamedTuple

from .. import config
from . import HEIGHT, WIDTH, folders, lock_signals, profile, settings, shared_game, windows
from .game_link import GameLink
from .lock_signals import OwnerStopped, Signal
from .progress import report
from .recorder import GAME, Recorder
from .script_lines import LET_GO_OF_CAMERA, QUIET_GAME, UNSEEN_PLAYER
from .windows import Size

MOD_ORGANIZER = "ModOrganizer.exe"
COUNTDOWN_S = 15                    # before keyboard and mouse are locked
LONGEST_LOCK_S = 2400
LOCKED_WITHIN_S = 30                # once OBS is ready
GAME_STARTS_WITHIN_S = 45
MAIN_MENU_WITHIN_S = 120
MAIN_MENU_SETTLES_S = 5
SAVE_LOADS_WITHIN_S = 90
SAVE_SETTLES_S = 3
QUITS_WITHIN_S = 8
GAME_CLOSES_WITHIN_S = 20
MOD_ORGANIZER_CLOSES_WITHIN_S = 8
SMALLEST_GAME_WINDOW = 800          # its other windows are narrower
TRIES_TO_FRONT = 20
BETWEEN_TRIES_S = 0.25


# ---------------------------------------------------------------- what start() has started

class Started(NamedTuple):
    """The process numbers of what start() has started; 0: not known."""

    game: int = 0
    mod_organizer: int = 0


def _started_file() -> Path:
    """Where the numbers are kept."""
    return folders.control() / "game.pid"


def _remember(started: Started) -> None:
    """Keeps the numbers for a later command."""
    _started_file().write_text(f"{started.game} {started.mod_organizer}", encoding="ascii")


def _remembered() -> Started:
    """What the last start() has started."""
    try:
        return Started(*map(int, _started_file().read_text(encoding="ascii").split()))
    except (OSError, ValueError, TypeError):
        return Started()


# ---------------------------------------------------------------- starting

def start() -> tuple[Recorder, GameLink]:
    """Starts everything. If something goes wrong, all of it is ended again."""
    shared_game.claim()
    link = GameLink()
    link.forget_last_game()
    try:
        _start_lock()
        recorder = Recorder().open()
        report("OBS is ready")
        _wait_for_lock()
        _start_game(link)
        time.sleep(1)
        load_save(link)
        link.run(QUIET_GAME, "hide the display")
        report("the save is loaded, the display is off")
    except OwnerStopped:
        raise
    except Exception:
        report("something went wrong: ending the game and OBS")
        stop()
        raise
    return recorder, link


def _start_lock() -> None:
    """Starts the program that counts down and then keeps keyboard and mouse away."""
    lock_signals.clear(*Signal)
    module = f"{__package__}.input_lock"
    command = [sys.executable, "-B", "-m", module, str(COUNTDOWN_S), str(LONGEST_LOCK_S)]
    windows.start_hidden(command, config.REPOSITORY / "tools")


def _wait_for_lock() -> None:
    """Waits until the countdown is over. The owner may stop it, and the lock may fail."""
    end = time.monotonic() + LOCKED_WITHIN_S
    while not lock_signals.is_set(Signal.LOCKED):
        lock_signals.stop_if_needed()
        if time.monotonic() > end:
            raise RuntimeError("keyboard and mouse could not be locked")
        time.sleep(0.2)
    report("keyboard and mouse are locked until the end; Esc three times stops")


def _start_game(link: GameLink) -> None:
    """Starts the game through Mod Organizer, waits for its main menu, and gives its window its size and place."""
    folder = config.mod_organizer()
    command = f'"{folder / MOD_ORGANIZER}" -p "{profile.NAME}" "moshortcut://:{settings.program()}"'
    organizer = windows.start_hidden(command, folder)
    _remember(Started(0, organizer))
    end = time.monotonic() + GAME_STARTS_WITHIN_S
    while not windows.process_named(GAME):
        if time.monotonic() > end:
            log = folder / "logs" / "mo_interface.log"
            raise RuntimeError(f"Mod Organizer has not started the game: see {log}")
        time.sleep(0.5)
    report("the game is starting")
    link.wait_until("the main menu", MAIN_MENU_WITHIN_S, lambda state: state.in_main_menu == 1, MAIN_MENU_SETTLES_S)
    game = windows.process_named(GAME)
    _remember(Started(game, organizer))
    report("main menu")
    _show_game(game)


def _show_game(game: int) -> None:
    """Shows the game's window without a frame. It never runs in full screen: it would cover the sign of the lock."""
    size = Size(WIDTH, HEIGHT)
    for window in windows.windows_of(game):
        if windows.inner_size(window).width < SMALLEST_GAME_WINDOW:
            continue
        windows.show_without_frame(window, size)
        windows.bring_to_front(window)
        now = windows.inner_size(window)
        report(f"window {now.width} x {now.height}")
        return


def load_save(link: GameLink) -> None:
    """Loads the save: everything is as at the beginning, and nobody is dead."""
    loads = link.answer().loads
    link.run([*LET_GO_OF_CAMERA, f'con_LoadGame "{profile.START_SAVE}"'], "load the save", ends_here=True)
    link.wait_until(
        "the save", SAVE_LOADS_WITHIN_S, lambda state: state.loads > loads and not state.in_menu, SAVE_SETTLES_S
    )
    link.run(UNSEEN_PLAYER, "hide the hands")


def bring_game_to_front() -> None:
    """The game is silent while another window is in front."""
    game = windows.process_named(GAME)
    for _ in range(TRIES_TO_FRONT):
        lock_signals.stop_if_needed()       # never pull it in front of somebody who wants the computer back
        if windows.process_in_front() == game:
            return
        for window in windows.windows_of(game):
            windows.bring_to_front(window)
        time.sleep(BETWEEN_TRIES_S)
    raise RuntimeError("the game's window does not come to the front: it would be recorded without sound")


# ---------------------------------------------------------------- ending

def stop() -> None:
    """Ends the game, Mod Organizer and OBS as far as start() has started them, and opens the lock."""
    # With one of these, the script that ends the game would not be sent.
    lock_signals.clear(Signal.OWNER_STOPPED, Signal.LOCK_FAILED)
    started = _remembered()
    game = windows.process_named(GAME)
    if game and game != started.game:
        report("a game is running that was not started for filming, or never came to its main menu: it is left alone")
    elif game:
        _end_game(game)
    _end_mod_organizer(started.mod_organizer)
    try:
        Recorder().attach().close()
    except (RuntimeError, OSError, ValueError):     # it isn't running
        pass
    lock_signals.give(Signal.OPEN_LOCK)
    shared_game.give_back()
    report("the game and OBS are closed, keyboard and mouse are free")


def _end_game(game: int) -> None:
    """Lets the game quit; by force only if it doesn't."""
    try:
        GameLink().run(["con_QuitGame"], "end the game", ends_here=True, seconds=QUITS_WITHIN_S)
    except RuntimeError as problem:
        report(problem)
    end = time.monotonic() + GAME_CLOSES_WITHIN_S
    while windows.process_named(GAME) and time.monotonic() < end:
        time.sleep(0.5)
    if windows.process_named(GAME) == game:
        windows.end_process(game, by_force=True)
        report("the game had to be ended by force")


def _end_mod_organizer(process: int) -> None:
    """The Mod Organizer that start() has opened closes by itself, except when it shows an error."""
    def is_open() -> bool:
        program = windows.program_of(process)
        return program is not None and program.name.lower() == MOD_ORGANIZER.lower()

    for by_force in (False, True):
        end = time.monotonic() + MOD_ORGANIZER_CLOSES_WITHIN_S
        while is_open() and time.monotonic() < end:
            time.sleep(0.5)
        if is_open() and not windows.process_named(GAME):
            windows.end_process(process, by_force)
