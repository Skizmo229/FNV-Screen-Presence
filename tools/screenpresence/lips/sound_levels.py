# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Simple measurements of a recording: how loud it is, and in which part of the sound.

The detector decides what a sound is; these say where one can't be. They work on a grid of moments of 0.02 s, which is
also how finely the speech model hears.
"""
from __future__ import annotations

import math
from typing import NamedTuple

import numpy as np

from ..faces.acting.lines import SAMPLE_RATE, Line

MOMENT_SECONDS = 0.02
MOMENT = int(MOMENT_SECONDS * SAMPLE_RATE)      # samples
MOMENTS_PER_STEP = 4                            # in one drawing of the face
FULL_SCALE = 32768

# what a voice is made of: its pitch, the vowels in three parts, and the hissing of s and sh in two
BANDS_HZ = ((60, 400), (400, 1000), (1000, 2000), (2000, 3500), (3500, 5500), (5500, 8000))
VOWEL_BANDS, VOICE_BANDS = slice(0, 3), slice(0, 5)

VOICED_HZ = (80, 1500)
NEARBY_MOMENTS = 12         # how far to each side the voice is compared with
VOICE_RANGE_DB = 35         # below the loudest parts of the line: no voice there

OPEN_HZ = (900, 3000)       # what comes out of open lips only
FINE_SECONDS = 0.01         # the grid of brightness_db() and envelope_db()
FINE = int(FINE_SECONDS * SAMPLE_RATE)


class VoiceLevel(NamedTuple):
    """For every moment: how many dB the voice is below its loudest nearby, and whether there is a voice at all."""

    below_loudest_db: np.ndarray
    has_voice: np.ndarray


def moments_in(line: Line) -> int:
    """How many moments a recording has."""
    return math.ceil(len(line.samples) / MOMENT)


def _spectrum(samples: np.ndarray, hop: int, window: int, count: int) -> tuple[np.ndarray, np.ndarray]:
    """(energy, frequency) for `count` windows that start `hop` samples apart."""
    frames = np.stack([samples[index * hop:index * hop + window] for index in range(count)])
    energy = np.abs(np.fft.rfft(frames * np.hanning(window))) ** 2
    return energy, np.fft.rfftfreq(window, 1 / SAMPLE_RATE)


def _between(energy: np.ndarray, frequencies: np.ndarray, low: float, high: float) -> np.ndarray:
    """The energy between two frequencies, for each window."""
    return energy[:, (frequencies >= low) & (frequencies < high)].sum(1)


def band_levels(line: Line, count: int) -> np.ndarray:
    """How strong each of BANDS_HZ is in every moment, as powers of ten compared with the loudest parts of the line."""
    samples = np.pad((line.samples / FULL_SCALE).astype(np.float32), (MOMENT, 3 * MOMENT))
    energy, frequencies = _spectrum(samples, MOMENT, 3 * MOMENT, count)
    levels = np.stack([np.log10(_between(energy, frequencies, *band) + 1e-6) for band in BANDS_HZ], 1)
    return levels - np.percentile(levels.max(1), 95)


def voice_level(line: Line, count: int) -> VoiceLevel:
    """Where the voice gets quieter, moment by moment."""
    samples = np.pad(line.samples, (MOMENT // 2, 2 * MOMENT))
    energy, frequencies = _spectrum(samples, MOMENT, 2 * MOMENT, count)
    level = 10 * np.log10(_between(energy, frequencies, *VOICED_HZ) + 1)
    padded = np.pad(level, NEARBY_MOMENTS, "edge")
    nearby = np.stack([padded[shift:shift + count] for shift in range(2 * NEARBY_MOMENTS + 1)])
    loudest = nearby.max(0)
    return VoiceLevel(loudest - level, loudest > np.percentile(level, 95) - VOICE_RANGE_DB)


def brightness_db(line: Line) -> np.ndarray:
    """Every 0.01 s: how much sound comes out that only open lips let through."""
    samples = np.pad(line.samples / FULL_SCALE, (2 * FINE, 6 * FINE))
    energy, frequencies = _spectrum(samples, FINE, 4 * FINE, len(samples) // FINE - 6)
    return 10 * np.log10(_between(energy, frequencies, *OPEN_HZ) + 1e-7)


def envelope_db(line: Line) -> np.ndarray:
    """Every 0.01 s: how loud the recording is."""
    samples = np.pad(line.samples / FULL_SCALE, (FINE, 10 * FINE))
    windows = [samples[index * FINE:(index + 2) * FINE] for index in range(len(samples) // FINE - 2)]
    return 20 * np.log10(np.array([np.sqrt((window ** 2).mean()) for window in windows]) + 1e-6)
