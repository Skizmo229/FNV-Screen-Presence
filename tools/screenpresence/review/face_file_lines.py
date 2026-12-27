# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Reads the lines back out of a ScreenPresence_<Name>.dat, to see what changed between two of them.

The lines are the last part of the file (docs/FACE-FILES.md). Where it begins isn't written anywhere, but every line
starts with its name, so they are found by that.
"""
from __future__ import annotations

import hashlib
from collections.abc import Iterable
from pathlib import Path

from ..faces.export.lines import COUNT, LINE, NAME_SIZE, STEP

# The aspects of a step and the bytes that say something about them, in the order of export/lines.py
ASPECTS = {"mouth": slice(0, 1), "eyes": slice(1, 2), "brows": slice(2, 6), "head": slice(8, STEP.size)}


class FaceFile:
    """The lines of one face file, by the names of their voice files."""

    def __init__(self, path: Path, line_names: Iterable[str]) -> None:
        self.path = path
        data = path.read_bytes()
        self._lines: dict[str, bytes] = {}
        first = len(data)
        for name in line_names:
            place = data.rfind(name.encode().ljust(NAME_SIZE, b"\0"))
            if place < 0:
                continue
            _, _, count = LINE.unpack_from(data, place)
            steps = place + LINE.size
            self._lines[name] = data[steps:steps + count * STEP.size]
            first = min(first, place)
        self.drawings_digest = hashlib.md5(data[:max(0, first - COUNT.size)]).hexdigest()

    def __contains__(self, name: str) -> bool:
        """Whether the file has this line."""
        return name in self._lines

    def steps(self, name: str) -> bytes:
        """How the line is acted, as the plugin reads it."""
        return self._lines[name]


def different_steps(before: bytes, now: bytes) -> dict[int, set[str]]:
    """{step: the aspects of it that differ} for two versions of a line. Steps that only one of them has count too."""
    different = {}
    for step in range(max(len(before), len(now)) // STEP.size):
        place = slice(step * STEP.size, (step + 1) * STEP.size)
        old, new = before[place], now[place]
        aspects = {name for name, part in ASPECTS.items() if old[part] != new[part]}
        if aspects:
            different[step] = aspects
    return different
