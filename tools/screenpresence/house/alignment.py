# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Finds where the sound of a piece is in its video.

The generator puts a little video before and after the sound (0.8 s before it in the first test), so a video is lined up
with its piece before it is cut. The two sounds are compared at every shift at once, with a Fourier transform.
"""
from __future__ import annotations

from pathlib import Path
from typing import NamedTuple

import numpy as np

from ..ffmpeg import run_ffmpeg

SAMPLE_RATE = 8000          # enough to compare speech
GOOD_MATCH = 0.6            # below this, the video belongs to another piece


class Alignment(NamedTuple):
    """How much later the sound starts in the video, and how alike the two are (1 = the same)."""

    offset_s: float
    match: float


def _read_sound(path: Path) -> np.ndarray:
    """The sound of a file, as one channel."""
    raw = run_ffmpeg(["-i", path, "-f", "s16le", "-ac", "1", "-ar", str(SAMPLE_RATE), "-"])
    return np.frombuffer(raw, np.int16).astype(np.float64)


def _likeness(video: np.ndarray, piece: np.ndarray, shift: int) -> float:
    """How alike they are where they overlap."""
    if shift >= 0:
        first, second = video[shift:shift + len(piece)], piece[:len(video) - shift]
    else:
        first, second = video[:len(piece) + shift], piece[-shift:-shift + len(video)]
    length = min(len(first), len(second))
    first, second = first[:length], second[:length]
    return float(np.dot(first, second) / (np.linalg.norm(first) * np.linalg.norm(second) + 1e-9))


def align(video_path: Path, piece_path: Path) -> Alignment:
    """Lines a video up with the sound of its piece."""
    video, piece = _read_sound(video_path), _read_sound(piece_path)
    size = 1 << int(np.ceil(np.log2(len(video) + len(piece))))
    spectrum = np.fft.rfft(video, size) * np.conj(np.fft.rfft(piece, size))
    shift = int(np.argmax(np.fft.irfft(spectrum, size)))
    if shift > size // 2:
        shift -= size
    return Alignment(shift / SAMPLE_RATE, _likeness(video, piece, shift))
