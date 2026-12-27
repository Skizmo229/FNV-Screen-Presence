# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Where things are: the repository's own folders, and the game and the workspace as local.toml names them.

Every other module asks here, so no path of anybody's computer is written anywhere else. local.example.toml explains
the settings; docs/WORKSPACE.md says what the workspace holds.
"""
from __future__ import annotations

import functools
import tomllib
from pathlib import Path

REPOSITORY = Path(__file__).resolve().parents[2]
DATA = REPOSITORY / "data"                      # what was written by hand for the faces and the videos
PLUGIN = REPOSITORY / "plugin" / "ScreenPresence"
BUILD = REPOSITORY / "build"                    # everything the tools make
FACE_FILES = BUILD / "faces"                    # ScreenPresence_<Name>.dat
MOD = BUILD / "mod"                             # the mod as it is installed
DIST = REPOSITORY / "dist"                      # the downloads
LOCAL_SETTINGS = REPOSITORY / "local.toml"


class NotConfigured(RuntimeError):
    """local.toml is missing, or lacks what a tool needs. The message says what to do."""


@functools.lru_cache(1)
def local_settings() -> dict:
    """The contents of local.toml; empty if there is none."""
    if not LOCAL_SETTINGS.exists():
        return {}
    with open(LOCAL_SETTINGS, "rb") as file:
        return tomllib.load(file)


def _folder(section: str, purpose: str) -> Path:
    """The folder that this section of local.toml names."""
    name = local_settings().get(section, {}).get("folder")
    if not name:
        raise NotConfigured(
            f"{purpose} is not known: copy local.example.toml to local.toml and set folder under [{section}]"
        )
    folder = Path(name)
    if not folder.is_dir():
        raise NotConfigured(f"{purpose} is not at {folder} (local.toml, [{section}])")
    return folder


def game_folder() -> Path:
    """The folder of FalloutNV.exe."""
    return _folder("game", "the game")


def game_data() -> Path:
    """The game's Data folder."""
    return game_folder() / "Data"


def workspace() -> Path:
    """The folder of everything that can't be in the repository."""
    return _folder("workspace", "the workspace")


def mod_organizer() -> Path:
    """The folder of the Mod Organizer 2 that is used for tests."""
    return _folder("mod_organizer", "Mod Organizer")
