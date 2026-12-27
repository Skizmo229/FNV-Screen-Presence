# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Checks a recording: is every voice in it, and does the picture stutter?

A script can ask the game to play a voice, but the game doesn't say whether it did. So the voice is looked for in the
recording itself. That also tells exactly when it starts, and the trailer is cut at those times.
"""
from __future__ import annotations

from collections.abc import Mapping, Sequence
from pathlib import Path
from typing import NamedTuple

import numpy as np
from scipy.ndimage import median_filter

from ..ffmpeg import run_ffmpeg
from . import voices
from .shots import Shot
from .takes import HeardVoice

SMALL_WIDTH, SMALL_HEIGHT = 640, 360        # large enough to see whether two pictures are the same
# A picture is a repeated one if it hardly differs from the one before, but the ones around it do.
HARDLY = 0.02                               # mean difference of a pixel, of 255
MUCH_LESS_THAN_USUAL = 0.3
USUAL_OVER = 31                             # so many pictures say what is usual
MOVES = 0.1                                 # if it usually differs less than this, nothing moves in it
NOT_BLACK = 3

# A take is smooth if fewer pictures are repeated, and none stands still for longer.
MOST_REPEATED = 0.01
LONGEST_HANG = 2


class Stutter(NamedTuple):
    """How a picture stutters."""

    repeated: float                         # share of the pictures that come twice
    longest_hang: int                       # for how many pictures in a row it stood still at most

    def is_smooth(self) -> bool:
        """Whether nobody will notice it."""
        return self.repeated < MOST_REPEATED and self.longest_hang <= LONGEST_HANG


# of a recording that isn't worth looking at
WORST = Stutter(1.0, 99)


def hear_voices(file: Path, shot: Shot, voice_files: Mapping[str, Path]) -> tuple[HeardVoice, ...]:
    """Where each voice of a shot is in its recording."""
    recording = voices.samples(file)
    heard = []
    for line in shot.lines:
        voice = voices.samples(voice_files[line.voice])
        at_s, sure = voices.find(recording, voice)
        seconds = round(voices.seconds_of(voice), 3)
        heard.append(HeardVoice(voices.name_of(line.voice), round(at_s, 3), seconds, round(sure, 2)))
    return tuple(heard)


def measure_stutter(file: Path, shot: Shot, heard: Sequence[HeardVoice]) -> Stutter:
    """How the picture stutters in the part of a recording that the trailer uses."""
    begin_s = max(0, heard[0].at_s - shot.cut.before_s)
    seconds = heard[-1].at_s + heard[-1].seconds + shot.cut.after_s - begin_s
    raw = run_ffmpeg([
        "-hwaccel", "auto", "-ss", f"{begin_s:.3f}", "-i", file, "-t", f"{seconds:.3f}",
        "-vf", f"scale={SMALL_WIDTH}:{SMALL_HEIGHT}:flags=area,format=gray", "-fps_mode", "passthrough",
        "-f", "rawvideo", "-",
    ])
    pictures = np.frombuffer(raw, np.uint8).reshape(-1, SMALL_HEIGHT * SMALL_WIDTH)
    return stutter_of(pictures)


def stutter_of(pictures: np.ndarray) -> Stutter:
    """How a sequence of grey pictures stutters: pictures x pixels."""
    differences = np.array([
        np.abs(after.astype(np.int16) - before).mean() for before, after in zip(pictures[:-1], pictures[1:])
    ])
    usual = median_filter(differences, USUAL_OVER)
    brightness = pictures[1:].mean(1)
    is_same = (differences < HARDLY) | (differences < MUCH_LESS_THAN_USUAL * usual)
    repeated = is_same & (usual > MOVES) & (brightness > NOT_BLACK)
    longest = here = 1
    for again in repeated:
        here = here + 1 if again else 1
        longest = max(longest, here)
    return Stutter(float(repeated.mean()), longest)
