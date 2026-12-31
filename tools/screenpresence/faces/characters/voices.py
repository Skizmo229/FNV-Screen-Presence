# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Where the recordings of the Securitrons are."""
from __future__ import annotations

from ...fnv.dialogue import VoiceSource

GAME_VOICES = ("Fallout - Voices1.bsa", "Update.bsa")   # a file in the second replaces the one in the first

# Victor's voice: he, the police and army robots, and the robot that Mr. House speaks through at Hoover Dam share it.
SECURITRON_VOICE = VoiceSource(r"falloutnv.esm\robotvictor", GAME_VOICES, "FalloutNV.esm")


def base_game_voice(folder: str) -> VoiceSource:
    """The recordings in one of the voice folders of the base game."""
    return VoiceSource(rf"falloutnv.esm\{folder}", GAME_VOICES, "FalloutNV.esm")


def old_world_blues_voice(folder: str) -> VoiceSource:
    """The recordings in one of the voice folders of Old World Blues."""
    return VoiceSource(rf"oldworldblues.esm\{folder}", ("OldWorldBlues - Main.bsa",), "OldWorldBlues.esm")


def voice_of_mod(
    mod: str, plugin: str, folder: str, archives: tuple[str, ...] = (), masters: int = 1
) -> VoiceSource:
    """The recordings that a mod brings along. mod: its folder in the workspace's other_mods."""
    return VoiceSource(rf"{plugin}\{folder}", archives, plugin, mod, masters)
