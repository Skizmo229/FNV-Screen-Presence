# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Sounds and single pictures of recordings, read with ffmpeg."""
from __future__ import annotations

from collections.abc import Sequence
from pathlib import Path
from typing import NamedTuple

import numpy as np

from ..ffmpeg import run_ffmpeg
from . import HEIGHT, WIDTH

SHEET_WIDTH = 1280                  # of each picture on a contact sheet


class Moment(NamedTuple):
    """A moment of a recording."""

    file: Path
    second: float


def mono(file: Path, rate: int) -> np.ndarray:
    """The sound of a recording, all channels in one."""
    raw = run_ffmpeg(["-i", file, "-vn", "-ac", "1", "-ar", str(rate), "-f", "f32le", "-"])
    return np.frombuffer(raw, np.float32)


def stereo(file: Path, rate: int, begin_s: float = 0.0, seconds: float | None = None) -> np.ndarray:
    """The sound of a part of a recording: samples x 2."""
    length = ["-t", f"{seconds:.4f}"] if seconds else []
    options = ["-ss", f"{begin_s:.4f}", *length, "-i", file, "-vn", "-ac", "2", "-ar", str(rate), "-f", "f32le", "-"]
    return np.frombuffer(run_ffmpeg(options), np.float32).reshape(-1, 2).astype(np.float64)


def picture(moment: Moment, grade: str | None = None) -> np.ndarray:
    """A picture of a recording: height x width x red, green, blue. grade: an ffmpeg filter for it."""
    filters = f"scale={WIDTH}:{HEIGHT}" + (f",{grade}" if grade else "")
    options = ["-ss", f"{moment.second:.4f}", "-i", moment.file, "-frames:v", "1", "-vf", filters]
    raw = run_ffmpeg([*options, "-pix_fmt", "rgb24", "-f", "rawvideo", "-"])
    return np.frombuffer(raw, np.uint8).reshape(HEIGHT, WIDTH, 3)


def contact_sheet(moments: Sequence[Moment], out: Path) -> None:
    """These pictures side by side in one .jpg."""
    inputs: list[str | Path] = []
    for moment in moments:
        inputs += ["-ss", f"{moment.second:.2f}", "-i", moment.file]
    numbers = range(len(moments))
    smaller = "".join(f"[{number}:v]scale={SHEET_WIDTH}:-2[p{number}];" for number in numbers)
    joined = "".join(f"[p{number}]" for number in numbers)
    joined += f"hstack={len(moments)}" if len(moments) > 1 else "null"
    run_ffmpeg([*inputs, "-filter_complex", smaller + joined, "-frames:v", "1", "-q:v", "3", out])
