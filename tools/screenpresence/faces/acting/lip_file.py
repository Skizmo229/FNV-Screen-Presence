# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The game's lip files (.lip): for every thirtieth of a second, 33 values from 0 to 1 that move a face.

The first sixteen are mouth sounds. They are often early or late and sometimes miss words, so the mouths of the
Securitrons don't use them (screenpresence.lips finds the sounds instead). The blinks, brows and head movements are
good.
"""
from __future__ import annotations

import struct
from dataclasses import dataclass

import numpy as np

from .vocabulary import STEP_SECONDS

FRAMES_PER_SECOND = 30
FRAMES_PER_STEP = 3     # a step is a little shorter than this many frames
VALUES = 33             # in each frame
HEADER_SIZE = 12        # not compressed; what follows is

# places of the values that are used; the turns of the head are in radians
BLINK = 16              # of the left eye; the right one is always the same
RAISED_BROWS = slice(22, 24)
HEAD_NOD, HEAD_LEAN, HEAD_TURN = 30, 31, 32


@dataclass(frozen=True)
class LipFile:
    """The frames of a lip file. first_frame can be below 0: the face may move before the voice starts."""

    first_frame: int
    frames: np.ndarray

    def during(self, step: int) -> np.ndarray:
        """The frames that are seen in this step; none after the end."""
        start = max(0, int(round(step * STEP_SECONDS * FRAMES_PER_SECOND)) - self.first_frame)
        return self.frames[start:start + FRAMES_PER_STEP]

    def average(self, step: int) -> np.ndarray:
        """Each value's average in this step; 0 after the end."""
        frames = self.during(step)
        if not len(frames):
            frames = np.zeros((1, VALUES), np.float32)
        return frames.mean(0)


def _decompress(data: bytes) -> bytes:
    """Undoes the compression: a zero byte is followed by the number of zeros it stands for."""
    out = bytearray()
    position = HEADER_SIZE
    while position < len(data):
        if data[position]:
            out.append(data[position])
            position += 1
        else:
            out += bytes(struct.unpack_from("<H", data, position + 1)[0])
            position += 3
    return bytes(out)


def read_lip_file(data: bytes) -> LipFile:
    """Reads a lip file."""
    contents = _decompress(data)
    count, first_frame = struct.unpack_from("<Ii", contents, 0)
    size = count * VALUES * 4
    return LipFile(first_frame, np.frombuffer(contents[8:8 + size], "<f4").reshape(count, VALUES))
