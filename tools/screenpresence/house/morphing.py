# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Turns one picture of him into another, so that he moves there instead of fading.

The work is done by morph_loop.exe, which uses the same code as the plugin does in the game (face_morph.h). It closes a
loop here: the last pictures of a stretch turn into its first ones while both keep moving.
"""
from __future__ import annotations

import subprocess

from . import folders
from .video import BYTES_PER_PIXEL

JOIN_S = 0.48               # so long one pose takes to turn into another


def join_length(count: int, fps: float) -> int:
    """How many pictures at the end of a loop of so many pictures turn into its beginning."""
    return min(round(JOIN_S * fps), count // 3)


def require_program() -> None:
    """Stops with an explanation if the program hasn't been built."""
    if not folders.MORPH_PROGRAM.exists():
        raise SystemExit(f"{folders.MORPH_PROGRAM} is missing: docs/BUILDING.md tells how to build it")


def join(ending: bytes, beginning: bytes, width: int, height: int) -> bytes:
    """Raw pictures that go from the ending's to the beginning's; both have the same number of them."""
    size = width * height * BYTES_PER_PIXEL
    count = len(ending) // size
    pairs = b"".join(
        pictures[index * size:(index + 1) * size] for index in range(count) for pictures in (ending, beginning)
    )
    command = [str(folders.MORPH_PROGRAM), str(width), str(height), str(count)]
    return subprocess.run(command, input=pairs, check=True, stdout=subprocess.PIPE).stdout
