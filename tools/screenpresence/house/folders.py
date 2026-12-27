# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Where the material for Mr. House's videos is: folders of the workspace, and the hand-made tables of the repository.

They are functions because the workspace is only known once local.toml has been read.
"""
from __future__ import annotations

from pathlib import Path

from .. import config
from .clip_names import IDLE

TABLES = config.DATA / "house"                      # grouping, directions and other tables made by hand
MORPH_PROGRAM = config.BUILD / "tools" / "morph_loop.exe"
DISTANCE_PROGRAM = config.BUILD / "tools" / "face_distance.exe"


def videos() -> Path:
    """Scripts, recordings, generated videos and clips."""
    return config.workspace() / "house"


def inputs() -> Path:
    """What the generator gets besides the sound, and what the cutting needs: portraits, tint tables, blinks."""
    return config.workspace() / "house_inputs"


def clips() -> Path:
    """The clips of the big screen, in full quality."""
    return videos() / "clips"


def dam_clips() -> Path:
    """The clips of his robot at Hoover Dam."""
    return videos() / "dam" / "clips"


def dam_screens() -> Path:
    """The clips of the screens in Hoover Dam's power plant."""
    return videos() / "dam" / "screens"


def idle() -> Path:
    """The loop for when nobody talks to him."""
    return clips() / IDLE


def blink_library() -> Path:
    """His own blinks, as blinks.py keeps them."""
    return inputs() / "blinks.npz"


def small_copies() -> Path:
    """The copies for the download."""
    return config.workspace() / "release"


def mod_textures() -> Path:
    """The pictures that replace textures of the game."""
    return config.workspace() / "mod_textures"
