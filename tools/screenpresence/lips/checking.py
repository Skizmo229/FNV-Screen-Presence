# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The step `check`: what a viewer would notice about the mouths of a face.

- drawings that fit no sound that is likely then, half a drawing of tolerance included (needs `align`)
- a mouth that is shut although the voice is loud, or open although it's silent, for two drawings or more

Yes Man, whose lips were judged good, has 0.7 % shut and loud and less than 0.1 % open and silent.
"""
from __future__ import annotations

from collections.abc import Sequence

import numpy as np

from ..faces.acting.character import Character
from ..faces.acting.lines import Line, read_lines
from ..faces.acting.loudness import AUDIBLE, step_loudness
from ..faces.acting.performance import perform
from ..faces.acting.runs import runs_of
from ..faces.acting.script import read_script
from ..faces.acting.vocabulary import STEP_SECONDS
from . import work_files
from .lexicon import all_sounds
from .mouth_fit import SOUNDS_OF_MOUTH, during, places_of
from .sound_levels import MOMENTS_PER_STEP

LEAST_LIKELY = 0.12         # a mouth fits if one of its sounds is at least this likely in some moment
FEWEST_MOMENTS = 3          # a drawing at the end of a recording with fewer isn't judged
LOUD, SILENT = 0.45, 0.1
OPEN_MOUTHS = ("wide", "big", "half", "oh")
NOTICED = 2                 # drawings in a row


def _noticed(flags: Sequence[bool]) -> list[range]:
    """The rows of flagged drawings that are long enough to be noticed."""
    return [run for run in runs_of(flags) if len(run) >= NOTICED]


def _describe(line: Line, what: str, runs: Sequence[range]) -> list[str]:
    """Where in a line something is wrong."""
    return [f"{line.id} {run.start * STEP_SECONDS:.2f}-{run.stop * STEP_SECONDS:.2f} {what}" for run in runs]


def _unfitting(mouths: Sequence[str], loudness: np.ndarray, probability: np.ndarray) -> list[bool | None]:
    """For each drawing whether its mouth fits no likely sound; None if it can't be judged."""
    answers: list[bool | None] = []
    for step, mouth in enumerate(mouths):
        moments = min(len(probability), (step + 1) * MOMENTS_PER_STEP) - step * MOMENTS_PER_STEP
        if moments < FEWEST_MOMENTS or loudness[step] < AUDIBLE:
            answers.append(None)
            continue
        likely = during(probability, step, 1).max(0)
        answers.append(bool(likely[places_of(SOUNDS_OF_MOUTH[mouth])].max() < LEAST_LIKELY))
    return answers


def _likeliest(probability: np.ndarray, step: int) -> str:
    """The sound that is most likely in a drawing."""
    return all_sounds()[int(during(probability, step).mean(0).argmax())]


def check(character: Character, details: bool = False) -> None:
    """Prints the shares, and with details every place."""
    script = read_script(character)
    likely = work_files.Likely(character) if work_files.likely_file(character).exists() else None
    drawings = shut = opened = judged = unfitting = 0
    places: list[str] = []
    for line in read_lines(character):
        if not line.text.strip():
            continue
        mouths = [step.mouth for step in perform(line, script)]
        loudness = step_loudness(line.samples, len(mouths))
        drawings += len(mouths)
        shut_loud = _noticed([mouth == "closed" and loud > LOUD for mouth, loud in zip(mouths, loudness)])
        open_silent = _noticed([mouth in OPEN_MOUTHS and loud < SILENT for mouth, loud in zip(mouths, loudness)])
        shut += sum(map(len, shut_loud))
        opened += sum(map(len, open_silent))
        places += _describe(line, "shut and loud", shut_loud) + _describe(line, "open and silent", open_silent)
        if likely:
            probability = likely.probability(line.id)
            answers = _unfitting(mouths, loudness, probability)
            judged += sum(answer is not None for answer in answers)
            unfitting += sum(answer is True for answer in answers)
            places += [
                f"{line.id} {step * STEP_SECONDS:.2f} {mouths[step]}, but {_likeliest(probability, step)} is heard"
                for step, answer in enumerate(answers) if answer
            ]
    print(f"{character.name}: {drawings} drawings")
    print(f"shut and loud {shut / drawings:.2%}, open and silent {opened / drawings:.2%}")
    if likely:
        print(f"no likely sound fits {unfitting / judged:.1%} of {judged} drawings")
    else:
        print("run `align` to compare the mouths with what is heard")
    if details:
        print("\n".join(places))
