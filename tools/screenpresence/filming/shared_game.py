# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Asks for the game where other programs start it too, and gives it back: with the two commands that local.toml names.

That this session has got the game is kept in a file, because the command that ends the game is a program of its own.
Without that file nothing is given back: then somebody else may have the game.
"""
from __future__ import annotations

import subprocess
from collections.abc import Iterator
from contextlib import contextmanager
from pathlib import Path

from ..packaging import NotReady, mod_organizer
from . import folders, settings


def _mark() -> Path:
    """The file that is there while the game is ours."""
    return folders.control() / "game.claimed"


def claim() -> None:
    """Makes sure that nobody has the game or Mod Organizer open, and asks for the game."""
    running = mod_organizer.running_programs()
    if running:
        raise NotReady(f"{' and '.join(running)} is running: close it first")
    command = settings.claim_command()
    if not command:
        return
    result = subprocess.run(command, capture_output=True, text=True, check=False)
    if result.returncode:
        _mark().unlink(missing_ok=True)         # one that an earlier session has left says nothing any more
        raise NotReady(f"somebody else has the game now: {result.stdout.strip()}")
    _mark().parent.mkdir(parents=True, exist_ok=True)
    _mark().touch()


def give_back() -> None:
    """The others may have the game, if this session has got it."""
    if not _mark().exists():
        return
    command = settings.release_command()
    if command:
        subprocess.run(command, capture_output=True, check=False)
    _mark().unlink()


@contextmanager
def to_ourselves() -> Iterator[None]:
    """For changes in Mod Organizer's folders: meanwhile nobody else starts the game."""
    claim()
    try:
        yield
    finally:
        give_back()
