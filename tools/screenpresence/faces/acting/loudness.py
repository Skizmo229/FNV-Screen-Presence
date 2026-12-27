# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""How loud a recording is in every step, and where it pauses."""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from .lines import SAMPLE_RATE, Line
from .runs import runs_of
from .vocabulary import STEP_SECONDS

SAMPLES_PER_STEP = round(STEP_SECONDS * SAMPLE_RATE)
RANGE_DB = 22           # this far below the loudest parts of a line counts as silent
NOISE_FLOOR_DB = 20     # below this there is nothing in the recording at all
AUDIBLE = 0.15          # quieter than this, a voice can't be heard
CLICK = 0.4             # a click or a breath stays below this
SHORTEST_PAUSE = 2      # steps


class Pause(NamedTuple):
    """A silence inside a line, in seconds."""

    start: float
    end: float


def step_loudness(samples: np.ndarray, count: int) -> np.ndarray:
    """How loud each of the first `count` steps is: from 0, silent, to 1, as loud as the loudest parts of the line."""
    length = count * SAMPLES_PER_STEP
    padded = np.pad(samples, (0, max(0, length - len(samples))))[:length].reshape(count, SAMPLES_PER_STEP)
    decibels = 20 * np.log10(np.sqrt((padded ** 2).mean(1)) + 1)
    if not (decibels > NOISE_FLOOR_DB).any():
        return np.zeros(count)
    loudest = np.percentile(decibels[decibels > NOISE_FLOOR_DB], 95)
    return ((decibels - loudest + RANGE_DB) / RANGE_DB).clip(0, 1)


def pauses(line: Line) -> list[Pause]:
    """Where the voice is silent for two steps or more; the silence before and after the line doesn't count."""
    loudness = step_loudness(line.samples, int(line.seconds / STEP_SECONDS))
    silent = loudness <= AUDIBLE
    # a click or a breath between two silent steps doesn't end a pause
    silent[1:-1] |= silent[:-2] & silent[2:] & (loudness[1:-1] < CLICK)
    return [
        Pause(run.start * STEP_SECONDS, run.stop * STEP_SECONDS)
        for run in runs_of(silent)
        if run.start > 0 and run.stop < len(loudness) and len(run) >= SHORTEST_PAUSE
    ]
