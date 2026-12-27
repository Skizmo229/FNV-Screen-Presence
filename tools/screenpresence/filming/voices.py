# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The voice files of the lines, taken out of the game's archives, and where they are in a recording."""
from __future__ import annotations

from collections.abc import Iterable, Sequence
from pathlib import Path

import numpy as np
from scipy.signal import butter, fftconvolve, sosfiltfilt

from .. import config
from ..fnv.bsa import Archive
from . import folders, media

RATE = 8000                                         # samples a second: enough to find a voice
SPEECH = butter(4, (250, 3000), "bandpass", fs=RATE, output="sos")
ARCHIVES_WITH_VOICES = ("voices", "oldworldblues")  # parts of their names
DATA_FOLDER = "data\\"                              # paths in an archive begin below it
SILENCE = 1e-9
# What find() says for a voice that is there: 0.65 to 1; for one that isn't: below 0.1.
IS_THERE = 0.25


def name_of(voice: str) -> str:
    """The name of a voice file, without its folders and its ending."""
    return voice.replace("\\", "/").rsplit("/", 1)[-1][:-len(".ogg")].lower()


def fetch(voices: Iterable[str], folder: Path | None = None) -> dict[str, Path]:
    """{voice file in the game: a copy of it}. Copies that are there already are used again."""
    folder = folder or folders.voices()
    copies = {voice: folder / f"{name_of(voice)}.ogg" for voice in voices}
    wanted = {
        voice.lower().removeprefix(DATA_FOLDER): copy for voice, copy in copies.items() if not copy.exists()
    }
    folder.mkdir(parents=True, exist_ok=True)
    for path in _archives() if wanted else ():
        with Archive(path) as archive:
            for entry in archive.entries:
                copy = wanted.pop(entry.path.lower(), None)
                if copy:
                    copy.write_bytes(archive.read(entry))
    if wanted:
        raise FileNotFoundError(f"not in the game's archives: {list(wanted)}")
    return copies


def _archives() -> list[Path]:
    """The game's archives that have voices."""
    return [
        path for path in sorted(config.game_data().glob("*.bsa"))
        if any(part in path.name.lower() for part in ARCHIVES_WITH_VOICES)
    ]


def samples(file: Path) -> np.ndarray:
    """The sound of a file, as find() needs it."""
    return media.mono(file, RATE)


def find(recording: np.ndarray, voice: np.ndarray) -> tuple[float, float]:
    """Where a voice is in a recording: (the second at which it starts, how sure that is, see IS_THERE)."""
    heard, wanted = (sosfiltfilt(SPEECH, sound.astype(np.float64)) for sound in (recording, voice))
    if len(heard) < len(wanted) or not wanted.any():
        return 0.0, 0.0
    likeness = fftconvolve(heard, wanted[::-1], "valid")
    power = fftconvolve(heard * heard, np.ones(len(wanted)), "valid")
    score = np.abs(likeness) / np.sqrt(np.maximum(power, SILENCE) * (wanted * wanted).sum())
    best = int(score.argmax())
    return best / RATE, float(score[best])


def seconds_of(sound: Sequence[float]) -> float:
    """How long a sound is."""
    return len(sound) / RATE
