# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The step `second-opinion`: asks another detector whether the mouths of better_lips.json fit better than those before.

It had no part in choosing them: it listens to another depth of the speech model, learns from other moments, and never
from this voice.
"""
from __future__ import annotations

import dataclasses

import numpy as np

from ..faces.acting.character import Character
from ..faces.acting.lines import read_lines
from ..faces.acting.performance import perform
from ..faces.acting.script import read_script
from .detector import Detector, examples_of, teachers_of
from .hearing import DEPTH_SIZE, read_heard
from .mouth_fit import fit_of
from .sound_levels import MOMENTS_PER_STEP

LAST_DEPTH = slice(DEPTH_SIZE, 2 * DEPTH_SIZE)
SEED, ROUNDS = 77, 900
CLEARLY_BETTER = 0.1        # by which the fit of a line's new mouths must be higher, or the line is listed


def second_opinion(character: Character) -> None:
    """Says how well the mouths before and now fit, and lists the lines it isn't sure about."""
    script = read_script(character)
    before = dataclasses.replace(script, better_lips={})
    examples, _ = examples_of(teachers_of(character), LAST_DEPTH)
    detector = Detector(examples, SEED, ROUNDS)
    heard = read_heard(character)
    fits, doubtful = [], []
    for line in read_lines(character):
        if line.id not in script.better_lips:
            continue
        probability = np.exp(detector.log_likely(heard[line.id][:, LAST_DEPTH]))
        line_fits = [
            (fit_of(old.mouth, probability, index), fit_of(new.mouth, probability, index))
            for index, (old, new) in enumerate(zip(perform(line, before), perform(line, script)))
            if old.mouth != new.mouth and (index + 1) * MOMENTS_PER_STEP <= len(probability)
        ]
        if not line_fits:
            continue
        fits += line_fits
        old_fit, new_fit = np.mean(line_fits, 0)
        if new_fit < old_fit + CLEARLY_BETTER:
            doubtful.append(f"{line.id} ({old_fit:.2f} -> {new_fit:.2f}, {len(line_fits)} drawings)")
    if not fits:
        print(f"{character.name} has no corrected mouths")
        return
    old_fit, new_fit = np.mean(fits, 0)
    better = np.mean([new > old for old, new in fits])
    print(f"{len(fits)} drawings: fit {old_fit:.2f} -> {new_fit:.2f}, better in {better:.0%}")
    print("not sure about:", ", ".join(doubtful) or "none")
