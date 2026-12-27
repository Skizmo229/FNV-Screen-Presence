# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Starts ffmpeg, which reads and writes all sounds, pictures and videos of the tools. It has to be on the path."""
from __future__ import annotations

import subprocess
from collections.abc import Sequence
from pathlib import Path

import numpy as np


def run_ffmpeg(arguments: Sequence[str | Path], sent: bytes | None = None) -> bytes:
    """Runs ffmpeg, with this as its input, and returns what it writes to its output."""
    command = ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", *map(str, arguments)]
    return subprocess.run(command, input=sent, check=True, stdout=subprocess.PIPE).stdout


def voice_samples(recording: bytes, rate: int) -> np.ndarray:
    """A voice file of the game as one channel with so many samples a second, from -32768 to 32767."""
    raw = run_ffmpeg(["-i", "pipe:0", "-f", "s16le", "-ac", "1", "-ar", str(rate), "pipe:1"], recording)
    return np.frombuffer(raw, np.int16)
