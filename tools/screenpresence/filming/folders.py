# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Where the files of the filming are: in the folder filming/ of the workspace, and a small one in the game's folder.

    filming/takes/      the recordings, <shot>_<number>.mkv, each with what was found out about it (.json) and a .jpg
    filming/checks/     the recordings of checks.py
    filming/trailer/    the finished trailer, and a picture of every shot
    filming/voices/     the voice files of the lines, taken out of the game's archives
    filming/obs/        the copy of OBS
    filming/raw/        a recording while it is being made
    filming/control/    how the programs talk to each other: orders for OBS, the signals of the lock, process numbers
    filming/music.*     music for the trailer, if there is any
"""
from __future__ import annotations

from pathlib import Path

from .. import config

MUSIC_FORMATS = (".mp3", ".wav", ".ogg", ".flac")
GAME_LINK = "ScreenPresenceFilming"         # in the game's folder; the helper mod has the same name in its scripts


def filming() -> Path:
    """The folder of everything that is filmed."""
    return config.workspace() / "filming"


def takes() -> Path:
    """The recordings of the shots."""
    return filming() / "takes"


def checks() -> Path:
    """The recordings of the checks."""
    return filming() / "checks"


def trailer() -> Path:
    """The finished trailer."""
    return filming() / "trailer"


def voices() -> Path:
    """The voice files."""
    return filming() / "voices"


def obs() -> Path:
    """The copy of OBS."""
    return filming() / "obs"


def raw() -> Path:
    """Where OBS writes."""
    return filming() / "raw"


def control() -> Path:
    """The small files through which the programs talk."""
    return filming() / "control"


def music() -> Path | None:
    """The music for the trailer, if somebody has put some there."""
    candidates = (filming() / f"music{ending}" for ending in MUSIC_FORMATS)
    return next((file for file in candidates if file.exists()), None)


def game_scripts() -> Path:
    """Where the helper mod looks for the next script."""
    return config.game_folder() / GAME_LINK / "live"


def game_state() -> Path:
    """Where the helper mod writes how the game is."""
    return config.game_folder() / GAME_LINK / "state.txt"


def plugin_log() -> Path:
    """The log of Screen Presence."""
    return config.game_folder() / "ScreenPresence.log"
