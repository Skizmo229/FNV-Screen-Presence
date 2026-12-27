# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The one command line of the project: python tools/sp.py <command>.

Each command hands its arguments over to the part of the package that does the work, and only that part is loaded. The
table COMMANDS is also what --help prints.
"""
from __future__ import annotations

import importlib
import shutil
import sys
from collections.abc import Callable, Sequence
from dataclasses import dataclass

from . import config
from .packaging import NotReady

PACKAGE = "screenpresence"
OUTSIDE_PROGRAMS = ("ffmpeg", "ffprobe")     # what the tools start besides their own programs


@dataclass(frozen=True)
class Command:
    """A command: its name, the module or package whose main() does it, and what --help says about it."""

    name: str
    module: str
    summary: str


@dataclass(frozen=True)
class Chapter:
    """Commands that belong together."""

    title: str
    commands: tuple[Command, ...]


CHAPTERS = (
    Chapter("Make the parts", (
        Command("build", "plugin_build", "compiles the plugin, its tests and the small tools (Visual Studio)"),
        Command("faces", "faces.export", "draws the Securitrons' faces and writes the files the plugin reads"),
        Command("preview", "faces.preview", "shows the drawn faces as pictures: every mouth, all eyes, every mood"),
        Command("cameras", "packaging.cameras", "writes the pictures of the security cameras in the penthouse"),
        Command("menu", "packaging.menu", 'writes the settings menu of the game; "menu docs": docs/SETTINGS.md'),
    )),
    Chapter("Put them together", (
        Command("mod", "packaging.mod_folder", "puts the whole mod together in build/mod"),
        Command("install", "packaging.install", "with --apply: puts it into Mod Organizer 2, to try it in the game"),
        Command("package", "packaging.package", "writes the downloads into dist/, checks them and tries them out"),
    )),
    Chapter("Check", (
        Command("test", "testing.run_tests", "runs every test that needs no game"),
        Command("film", "filming", "films the mod in the running game: what no test can show, or a trailer"),
        Command("review", "review", "pages on which every line is watched and judged before it goes into the game"),
    )),
    Chapter("Make the material", (
        Command("lips", "lips", "finds out which sound is spoken when, for the faces' mouths"),
        Command("house", "house", "turns generated videos into Mr. House's clips"),
    )),
)
COMMANDS = {command.name: command for chapter in CHAPTERS for command in chapter.commands}


def help_text() -> str:
    """The table of contents."""
    lines = ["python tools/sp.py <command> [arguments]"]
    for chapter in CHAPTERS:
        lines += ["", chapter.title]
        lines += [f"    {command.name:10}{command.summary}" for command in chapter.commands]
    lines += [
        "",
        "From nothing to a mod that can be tried out: build, faces all, cameras, mod, install --apply.",
        "python tools/sp.py <command> --help says more about a command, docs/BUILDING.md about all of it.",
    ]
    return "\n".join(lines)


def _main_of(command: Command) -> Callable[[Sequence[str]], object]:
    """The function that does a command. A package may have it in its __main__ module."""
    module = importlib.import_module(f"{PACKAGE}.{command.module}")
    if not hasattr(module, "main"):
        module = importlib.import_module(f"{PACKAGE}.{command.module}.__main__")
    return module.main


def _what_is_missing(problem: Exception) -> str | None:
    """What has to be installed first, if that is why a command failed."""
    if isinstance(problem, ModuleNotFoundError):
        package = (problem.name or PACKAGE).split(".")[0]
        if package != PACKAGE:
            return f"the Python package {package} isn't installed: requirements.txt says how to get it"
    # Windows doesn't say which program it couldn't start
    elif isinstance(problem, FileNotFoundError) and problem.filename is None:
        missing = [program for program in OUTSIDE_PROGRAMS if shutil.which(program) is None]
        if missing:
            return f"{' and '.join(missing)} can't be found: docs/BUILDING.md says what has to be on the path"
    return None


def main(arguments: Sequence[str] | None = None) -> None:
    """Does what the command line says."""
    arguments = list(sys.argv[1:] if arguments is None else arguments)
    if not arguments or arguments[0] in ("-h", "--help", "help"):
        print(help_text())
        return
    command = COMMANDS.get(arguments[0])
    if command is None:
        raise SystemExit(f"There is no command {arguments[0]}.\n\n{help_text()}")
    try:
        _main_of(command)(arguments[1:])
    except (NotReady, config.NotConfigured) as problem:
        raise SystemExit(str(problem)) from None
    except (ModuleNotFoundError, FileNotFoundError) as problem:
        missing = _what_is_missing(problem)
        if missing is None:
            raise
        raise SystemExit(missing) from None
