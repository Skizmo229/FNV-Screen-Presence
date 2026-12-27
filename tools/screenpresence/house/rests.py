# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""What he does after a line while the player picks an answer: his own silence as a loop, or the way into the idle.

A rest that is long and calm enough becomes a loop, <line>_rest.mp4: its last half second turns into its beginning. It
starts with that half second, so it goes on exactly where the line's clip ends, and waits.py makes it lively.

Some silences are no good for that: too short, with half shut eyes, or with a grin that grows. Then there is no such
file, and the plugin moves him from the clip's last picture into the idle, the slower the further he has to go.
"""
from __future__ import annotations

import json
import threading
from dataclasses import dataclass
from pathlib import Path

import numpy as np

from . import folders
from .morphing import join, join_length
from .stretches import Stretch
from .video import BYTES_PER_PIXEL, CLIP_VIDEO, PictureWriter, size_after
from .waits import WaitMaker

SETTLE_S = 0.35             # his face comes to rest about so long after the voice ends (measured)
SHORTEST_S = 2.0            # a shorter rest would repeat too visibly
MOST_DRIFT = 7.0            # brightness difference over a rest: 3 to 5 when he keeps still, 9 to 13 when he leans
WAYS_INTO_IDLE = folders.TABLES / "into_idle.json"


@dataclass(frozen=True)
class WayIntoIdle:
    """When he leaves for the idle after a line, in seconds after the end of the voice."""

    leave_s: float = SETTLE_S
    stop_s: float | None = None     # nothing of his own is used from here on: a blink begins that would be cut off


def read_ways_into_idle() -> dict[str, WayIntoIdle]:
    """The lines whose own silence is no good, from the table made by hand."""
    with open(WAYS_INTO_IDLE, encoding="utf-8") as file:
        return {line: WayIntoIdle(**way) for line, way in json.load(file).items()}


def _drift(pictures: bytes, width: int, height: int, join_pictures: int) -> float:
    """How different he looks at the two ends of a rest, just inside the part where they turn into each other."""
    green = np.frombuffer(pictures, np.uint8).reshape(-1, height, width, BYTES_PER_PIXEL)[:, 4::8, 4::8, 1]
    first, last = (green[index].astype(np.int16) for index in (join_pictures, len(green) - join_pictures - 1))
    return np.abs(first - last).mean()


class RestMaker:
    """Makes the loops, several at once if it is asked to; those that become lively one after the other."""

    def __init__(self, filters: str, wait_maker: WaitMaker | None) -> None:
        self._filters = filters
        self._width, self._height = size_after(filters)
        self._wait_maker = wait_maker
        self._one_at_a_time = threading.Lock()      # the graphics card has room for one

    def make(self, rest: Stretch, line: str, path: Path) -> bool:
        """Writes the loop after a line. False, and no file, if he moves too much for a loop."""
        pictures = rest.read(self._filters)
        size = self._width * self._height * BYTES_PER_PIXEL
        if len(pictures) != rest.count * size:
            raise SystemExit(f"{path}: {len(pictures) / size:.2f} pictures read, expected {rest.count}")
        shared = join_length(rest.count, rest.fps)
        drift = _drift(pictures, self._width, self._height, shared)
        if drift > MOST_DRIFT:
            # As a loop, his head would swing to and fro; the plugin lets him straighten up once.
            print(f"{line}: moves too much for a loop (drift {drift:.1f}), goes over into the idle")
            path.unlink(missing_ok=True)
            return False
        middle_end = (rest.count - shared) * size
        turned = join(pictures[middle_end:], pictures[:shared * size], self._width, self._height)
        self._write(turned + pictures[shared * size:middle_end], rest.fps, line, path)
        return True

    def _write(self, loop: bytes, fps: float, line: str, path: Path) -> None:
        """Encodes the loop, lively if that is wanted."""
        with PictureWriter(path, self._width, self._height, fps, CLIP_VIDEO) as writer:
            if self._wait_maker is None:
                writer.write(loop)
                return
            with self._one_at_a_time:
                wait = self._wait_maker.make(loop, self._width, self._height, fps, line)
                for picture in wait.pictures():
                    writer.write(picture)
            print(f"{line}: waits {writer.count / fps:.1f} s, blinks at {', '.join(wait.blinks)}")
