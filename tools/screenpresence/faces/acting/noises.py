# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""A robot that has noises instead of words: the jaw opens as far as the noise is loud, and the head jerks.

Every noise looks different, but the same each time: the dice are thrown with the number of the recording.
"""
from __future__ import annotations

import numpy as np

from .lines import Line
from .loudness import step_loudness
from .vocabulary import STEP_SECONDS, Head, Step

JAWS = ("closed", "small", "half", "wide", "big")
FEWEST_STEPS = 3
HEARD = 0.12                    # quieter than this, the jaw stays shut
JAW_BY_LOUDNESS, JAW_CHANCE = 3.4, 0.8      # how many sizes the loudest noise opens it, and how far chance changes that
EYES = ("open", "wide", "half", "right", "left")
LARGEST_JERK = Head(right=9, down=7, lean_deg=2.4)      # with the loudest noise


def perform_noise(line: Line) -> list[Step]:
    """The steps of a line that is only a noise."""
    count = max(FEWEST_STEPS, int(np.ceil(line.seconds / STEP_SECONDS)) + 1)
    loudness = step_loudness(line.samples, count)
    form_id = int(line.id.split("_")[0], 16)
    dice = np.random.default_rng(form_id)
    steps = []
    for loud in loudness:
        # the order in which the dice are thrown decides how each noise looks
        jaw = 0
        if loud >= HEARD:
            opening = 1 + JAW_BY_LOUDNESS * loud + dice.uniform(-JAW_CHANCE, JAW_CHANCE)
            jaw = int(np.clip(round(opening), 1, len(JAWS) - 1))
        eyes = str(dice.choice(EYES))
        lean_deg = float(dice.uniform(-1, 1) * LARGEST_JERK.lean_deg * loud)
        right = float(dice.uniform(-1, 1) * LARGEST_JERK.right * loud)
        down = float(dice.uniform(-1, 1) * LARGEST_JERK.down * loud)
        steps.append(Step(JAWS[jaw], eyes=eyes, head=Head(right, down, lean_deg)))
    return steps
