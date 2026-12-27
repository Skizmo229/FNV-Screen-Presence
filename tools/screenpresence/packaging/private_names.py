# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Finds folders and names of this computer in files that are about to be published.

A compiler writes the folder of its sources into a program, a video tool its command line into a video. They are nobody
else's business.
"""
from __future__ import annotations

import getpass
from collections.abc import Iterable
from pathlib import Path

from .. import config
from . import NotReady

END_OF_VIDEO = 1 << 16      # a video's notes are in its first or last bytes; the rest of it is pictures
SHORTEST_NAME = 5           # a shorter user name would be found by chance, "user" for example in every program
WIDE_TEXT = (".dll", ".ini", ".json", ".txt")   # these may have text with two bytes for each letter


def names_of_this_computer() -> list[str]:
    """What must not be in a published file: this computer's folders, as far as local.toml has them, and its user."""
    folders = {config.REPOSITORY, Path.home()}
    if config.REPOSITORY.parent != Path(config.REPOSITORY.anchor):
        folders.add(config.REPOSITORY.parent)       # the other projects beside this one
    for section in config.local_settings().values():
        if section.get("folder"):
            folders.add(Path(section["folder"]))
    names = {str(folder) for folder in folders} | {folder.as_posix() for folder in folders}
    user = getpass.getuser()
    if len(user) >= SHORTEST_NAME:
        names.add(user)
    return sorted(names)


def _contents(path: Path) -> bytes:
    """The part of a file that can have names in it."""
    if path.suffix != ".mp4":
        return path.read_bytes()
    with open(path, "rb") as file:
        start = file.read(END_OF_VIDEO)
        file.seek(max(0, path.stat().st_size - END_OF_VIDEO))
        return start + file.read()


def check(files: Iterable[Path], names: Iterable[str]) -> None:
    """Raises NotReady if one of the files has one of the names in it, in upper or lower case."""
    wanted = [(name, name.lower().encode("mbcs")) for name in names]
    for path in files:
        contents = _contents(path).lower()
        texts = [contents]
        if path.suffix in WIDE_TEXT:
            texts += [contents[::2], contents[1::2]]
        for name, letters in wanted:
            if any(letters in text for text in texts):
                raise NotReady(f"{path} has a name of this computer in it: {name}")
