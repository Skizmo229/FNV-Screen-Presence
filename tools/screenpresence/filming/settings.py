# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The section [filming] of local.toml: what is special to one computer. local.example.toml explains each setting."""
from __future__ import annotations

import os
from pathlib import Path

from .. import config

SECTION = "filming"
USUAL_PROGRAM = "NVSE"                      # what Mod Organizer calls the entry that starts the game with xNVSE


def _setting(name: str) -> object:
    """A setting, or None."""
    return config.local_settings().get(SECTION, {}).get(name)


def _needed(name: str, purpose: str) -> str:
    """A setting that filming can't do without."""
    value = _setting(name)
    if not value:
        raise config.NotConfigured(f"{purpose} is not known: set {name} under [{SECTION}] in local.toml")
    return str(value)


def profile() -> str:
    """The Mod Organizer profile that is copied for filming."""
    return _needed("profile", "the profile to copy for filming")


def save() -> str:
    """The saved game that is loaded: a name in the saves of that profile, or a path; without .fos."""
    return _needed("save", "the saved game to load")


def program() -> str:
    """The name of the program in Mod Organizer that starts the game."""
    return str(_setting("program") or USUAL_PROGRAM)


def installed_obs() -> Path:
    """The folder of the installed OBS, which is copied."""
    usual = Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "obs-studio"
    return Path(str(_setting("obs") or usual))


def claim_command() -> list[str]:
    """The command that asks for the game where other programs use it too; empty if there is none."""
    return [str(word) for word in _setting("claim") or ()]


def release_command() -> list[str]:
    """The command that gives the game back."""
    return [str(word) for word in _setting("release") or ()]


def teaser() -> Path | None:
    """A video that comes after the trailer, if there is one."""
    file = _setting("teaser")
    return Path(str(file)) if file else None
