# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The command line of the filming: python tools/sp.py film <command>

    install                 makes the profile for filming in Mod Organizer (it and the game closed)
    all                     everything: starts the game, films every shot, ends the game
    cut [shot=number ...]   puts the trailer together from the newest good takes; --help says more

    start                   only starts the game and OBS, and loads the save
    film [shot ...]         films these shots, or all of them, in the game that "start" has started
    still shot ...          two pictures of each: from where the camera starts and where it ends, to set it right
    check name ...          films things that no test can show
    stop                    ends the game and OBS, and frees keyboard and mouse

    glitches on|off         the mod's own glitches in the profile: off for the trailer, on for the checks of them
    cries recording ...     does the player cry out in these recordings?
    list                    all shots and checks

Keyboard and mouse are locked from "start" to "stop", after a countdown. Esc three times ends everything.
"""
from __future__ import annotations

import argparse
import sys
from collections.abc import Sequence
from pathlib import Path

from .. import config
from ..packaging import NotReady
from . import checks, lock_signals, player_cries, profile, session, shared_game, trailer, windows
from .film import FilmCrew
from .game_link import GameLink
from .lock_signals import LockFailed, OwnerStopped, Signal
from .progress import report
from .recorder import Recorder
from .shots import SHOT_BY_NAME


def _film_everything() -> None:
    """From the start of the game to its end."""
    crew = FilmCrew(*session.start())           # if this fails, it ends by itself what it has started
    try:
        crew.film(list(SHOT_BY_NAME))
    finally:
        if not lock_signals.is_set(Signal.OWNER_STOPPED):
            session.stop()


def _running() -> tuple[Recorder, GameLink]:
    """The game and the OBS that "start" has started."""
    return Recorder().attach(), GameLink()


def _list_all() -> None:
    """Prints the names of shots and checks."""
    for title, scenes in (("Shots", SHOT_BY_NAME), ("Checks", checks.CHECK_BY_NAME)):
        print(title)
        for name, scene in scenes.items():
            print(f"    {name:20}{scene.title}")


def _options(arguments: Sequence[str]) -> argparse.Namespace:
    """Reads the command line of every command but "cut"."""
    parser = argparse.ArgumentParser(
        prog="python tools/sp.py film", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    commands = parser.add_subparsers(dest="command", required=True, metavar="command")
    for name in ("install", "all", "cut", "start", "stop", "list"):
        commands.add_parser(name)
    commands.add_parser("film").add_argument("names", nargs="*", metavar="shot")
    commands.add_parser("still").add_argument("names", nargs="+", choices=SHOT_BY_NAME, metavar="shot")
    commands.add_parser("check").add_argument("names", nargs="+", choices=checks.CHECK_BY_NAME, metavar="name")
    commands.add_parser("glitches").add_argument("state", choices=("on", "off"))
    commands.add_parser("cries").add_argument("recordings", nargs="+", type=Path)
    options = parser.parse_args(arguments)
    if options.command == "film":
        unknown = [name for name in options.names if name not in SHOT_BY_NAME]
        if unknown:
            parser.error(f"there is no shot {', '.join(unknown)}: see list")
    return options


def _run(options: argparse.Namespace) -> None:
    """Does what the command line says."""
    match options.command:
        case "install":
            with shared_game.to_ourselves():
                profile.install()
        case "glitches":
            with shared_game.to_ourselves():
                profile.switch_glitches(options.state == "on")
        case "all":
            _film_everything()
        case "start":
            session.start()
        case "stop":
            session.stop()
        case "film":
            FilmCrew(*_running()).film(options.names or list(SHOT_BY_NAME))
        case "still":
            FilmCrew(*_running()).show_ends(options.names)
        case "check":
            checks.film(*_running(), options.names)
        case "cries":
            player_cries.main(options.recordings)
        case "list":
            _list_all()


def main(arguments: Sequence[str] | None = None) -> None:
    """Carries out a command. If the owner stops it, or the lock fails, everything is ended."""
    arguments = list(sys.argv[1:] if arguments is None else arguments)
    windows.use_real_pixels()
    if arguments[:1] == ["cut"]:
        trailer.main(arguments[1:])
        return
    options = _options(arguments)
    try:
        _run(options)
    except OwnerStopped:
        report("stopped by the owner")
        session.stop()
        raise SystemExit(1) from None
    except LockFailed:
        if lock_signals.is_set(Signal.LOCK_FAILED):     # otherwise all has been ended already
            session.stop()
        raise


if __name__ == "__main__":
    try:
        main()
    except (NotReady, config.NotConfigured) as problem:
        raise SystemExit(str(problem)) from None
