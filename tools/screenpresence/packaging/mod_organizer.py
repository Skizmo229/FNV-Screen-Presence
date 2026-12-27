# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""What install.py has to know about Mod Organizer 2: its folders, its programs, and the text files of a profile.

A profile is a folder with the list of mods (modlist.txt), the plugins that are on (plugins.txt) and their order
(loadorder.txt), the profile's own switches (settings.ini) and copies of the game's settings.
"""
from __future__ import annotations

import subprocess
from collections.abc import Callable, Collection, Iterable
from dataclasses import dataclass
from pathlib import Path

MODLIST = "modlist.txt"
PLUGIN_LISTS = ("plugins.txt", "loadorder.txt")
PROFILE_SETTINGS = "settings.ini"
PROGRAMS = ("ModOrganizer.exe", "FalloutNV.exe")
ON, OFF = "+", "-"          # the first letter of a mod in modlist.txt
COMMENT = "#"
GENERAL = "[General]"       # of a profile's settings.ini
OWN_SAVES = "LocalSaves=true"
# Files of a profile that a copy doesn't need: what programs and people have put aside.
BACKUPS = (".bak", ".before")


@dataclass(frozen=True)
class ModOrganizer:
    """An instance of Mod Organizer: a folder with the mods and the profiles in it."""

    folder: Path

    def mod(self, name: str) -> Path:
        """The folder of a mod."""
        return self.folder / "mods" / name

    def profile(self, name: str) -> Path:
        """The folder of a profile."""
        return self.folder / "profiles" / name

    def is_complete(self) -> bool:
        """Whether this is an instance at all."""
        return (self.folder / "mods").is_dir() and (self.folder / "profiles").is_dir()


def running_programs() -> list[str]:
    """Which of Mod Organizer and the game are open. Mod Organizer writes its lists again when it closes."""
    found = []
    for program in PROGRAMS:
        command = ["tasklist", "/FI", f"IMAGENAME eq {program}", "/NH"]
        result = subprocess.run(
            command, capture_output=True, text=True, check=True, creationflags=subprocess.CREATE_NO_WINDOW
        )
        if program.lower() in result.stdout.lower():
            found.append(program)
    return found


def make_link(link: Path, target: Path) -> None:
    """Makes a folder that is really another one (a junction, which needs no special rights)."""
    subprocess.run(
        ["cmd", "/c", "mklink", "/J", str(link), str(target)], check=True, capture_output=True,
        creationflags=subprocess.CREATE_NO_WINDOW,
    )


def read_lines(path: Path) -> list[str]:
    """The lines of a profile's file. Letters that aren't UTF-8 come out of write_lines as they went in."""
    return path.read_text(encoding="utf-8-sig", errors="surrogateescape").splitlines()


def write_lines(path: Path, lines: Iterable[str]) -> None:
    """Writes a profile's file."""
    text = "\n".join(lines) + "\n"
    path.write_text(text, encoding="utf-8", errors="surrogateescape", newline="\r\n")


def with_mod(lines: Iterable[str], mod: str, is_off: Callable[[str], bool]) -> list[str]:
    """A list of mods with this one on, above all others, and with the ones switched off for which is_off says so."""
    others = []
    for line in lines:
        state, name = line[:1], line[1:]
        if name == mod:
            continue
        others.append(OFF + name if state == ON and is_off(name) else line)
    first = 1 if others and others[0].startswith(COMMENT) else 0
    return others[:first] + [ON + mod] + others[first:]


def only_plugins(lines: Iterable[str], files: Collection[str]) -> list[str]:
    """A list of plugins without the ones that aren't among these files (in lower case)."""
    return [
        line for line in lines
        if line.startswith(COMMENT) or not line.strip() or line.lstrip("*").strip().lower() in files
    ]


def switches_of_copy(lines: Iterable[str]) -> list[str]:
    """The switches for a copy of a profile: it has its own saves, and doesn't write into the mods of the first one.

    Only the section [General] is kept; the others say into which mods the profile's programs write.
    """
    kept = [GENERAL, OWN_SAVES]
    section = ""
    for line in lines:
        if line.strip().startswith("["):
            section = line.strip().lower()
        elif section == GENERAL.lower() and line.strip() and not line.lower().startswith("localsaves"):
            kept.append(line)
    return kept
