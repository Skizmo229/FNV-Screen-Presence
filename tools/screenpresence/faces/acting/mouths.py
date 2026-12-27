# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The mouth in every step of a line, from the sounds that are spoken.

A step is about as long as a sound, so not every sound can have a drawing. In each step the sounds compete: the longer
one of them lasts within the step, and the more people look for its mouth, the sooner it wins. Afterwards three rules
put right what a viewer would notice at once:

- Lips that meet for a p, b or m, and teeth on the lip for an f or v, are always seen.
- Lips meet for a single drawing, and then the mouth is open again. Only a long "mmm" keeps them shut.
- While somebody laughs, the mouth opens with every "ha" and doesn't shut in between.

All numbers here were chosen by eye, watching lines that were judged one by one.
"""
from __future__ import annotations

from collections.abc import Sequence
from typing import NamedTuple

import numpy as np

from .loudness import AUDIBLE
from .plan import LAUGH
from .script import NOISE, Script, Sound
from .vocabulary import STEP_SECONDS

CLOSED = "closed"
REST = "rest"       # closed too, but only because nothing is said: no rule needs to show it
OPEN = "open"       # as wide as the voice is loud: one of OPEN_MOUTHS

OPEN_MOUTHS = ("small", "half", "wide", "big")
OPENING_LIMITS = (0.3, 0.47, 0.78)      # from which opening on the next larger one is taken
LEAST_OPENING, OPENING_BY_LOUDNESS = 0.5, 0.65


class Look(NamedTuple):
    """How a sound looks, or a part of it."""

    mouth: str
    prominence: float           # how readily it is seen, compared with the others in the same step
    share: float = 1            # of the sound's time
    opening: float = 0          # for OPEN: how wide, compared with how loud


LOOKS: dict[str, tuple[Look, ...]] = {
    **dict.fromkeys(("P", "B", "M"), (Look(CLOSED, 1.5),)),
    **dict.fromkeys(("F", "V"), (Look("fv", 1.4),)),
    **dict.fromkeys(("T", "D", "S", "Z"), (Look("teeth", 0.85),)),
    **dict.fromkeys(("CH", "JH", "SH", "ZH"), (Look("ch", 1.15),)),
    **dict.fromkeys(("K", "G", "NG", "HH"), (Look("small", 0.6),)),
    "TH": (Look("th", 1.15),),
    "DH": (Look("th", 1.0),),
    "N": (Look("n", 0.85),),
    "L": (Look("l", 0.9),),
    "R": (Look("r", 0.85),),
    "ER": (Look("r", 1.0),),
    "W": (Look("w", 1.2),),
    "Y": (Look("ee", 0.9),),
    "IY": (Look("ee", 1.0),),
    "IH": (Look("small", 0.95),),
    "UH": (Look("ooh", 0.9),),
    "UW": (Look("ooh", 1.1),),
    "AO": (Look("oh", 1.1),),
    "OW": (Look("oh", 1.1, 0.65), Look("ooh", 1.0, 0.35)),
    "OY": (Look("oh", 1.1, 0.6), Look("ee", 1.0, 0.4)),
    "AA": (Look(OPEN, 1.0, opening=0.8),),
    "AE": (Look(OPEN, 1.0, opening=0.75),),
    "AY": (Look(OPEN, 1.0, 0.6, 0.8), Look("ee", 0.9, 0.4)),
    "AW": (Look(OPEN, 1.0, 0.6, 0.8), Look("ooh", 0.9, 0.4)),
    "EY": (Look("half", 1.0, 0.5), Look("ee", 1.0, 0.5)),
    "EH": (Look(OPEN, 1.0, opening=0.5),),
    "AH": (Look(OPEN, 0.95, opening=0.42),),
    NOISE: (Look(OPEN, 1.0, opening=0.8),),
}
MUST_BE_SEEN = (CLOSED, "fv")           # everybody notices when these are missing
QUICKLY_SEEN = (CLOSED, "fv", "th", "w")    # a glimpse of these is enough
QUICK_SECONDS, USUAL_SECONDS = 0.04, 0.09   # so long a mouth has to last within a step to count fully
LEAST_SECONDS = 0.015                   # a mouth that must be seen, but lasts less than this in every step, isn't

EDGE_SECONDS = 0.01                     # a sound also counts this much before and after its time: it isn't exact
GAP_SECONDS = 0.1                       # without a sound for this long: the mouth rests, or is a little open
STOPS = ("P", "B", "T", "D", "K", "G", "HH")
STRETCHED_STOP_SECONDS = 0.2            # a stop that lasts longer and is loud has swallowed the start of the vowel
STOP_SECONDS = 0.1                      # what is left of it then
STRETCHED_STOP_LOUDNESS = 0.4
LONG_M_SECONDS, LONG_STOP_SECONDS = 0.14, 0.3   # from these on, lips that meet stay shut for more than a drawing
LOUD_PENALTY = 0.05                     # of steps in which the lips are shut equally long, the quieter one is kept

LAUGH_BIG, LAUGH_WIDE = 0.5, 0.2        # loudness from which a laughing mouth is big, or wide


class Part(NamedTuple):
    """A stretch of time with one mouth: a sound, a part of one, or a gap between them."""

    start: float
    end: float
    mouth: str
    prominence: float
    opening: float


class Candidates(NamedTuple):
    """The mouths that compete in one step."""

    seconds: dict[str, float]   # how long each of them lasts within the step
    scores: dict[str, float]


def _is_hum(sounds: Sequence[Sound]) -> bool:
    """Whether the whole line is only hummed: then the mouth stays shut, also for its noises."""
    return all(sound.name == NOISE or LOOKS[sound.name][0].mouth in (CLOSED, "small") for sound in sounds)


def _during(loudness: np.ndarray, start: float, end: float) -> np.ndarray:
    """The loudness of the steps that this time touches."""
    return loudness[int(start / STEP_SECONDS):int(end / STEP_SECONDS) + 1]


def _parts_of(sounds: Sequence[Sound], loudness: np.ndarray, holds_glides: bool) -> list[Part]:
    """The line as a row of mouths in time."""
    parts = []
    hum = _is_hum(sounds)
    before = 0.0
    for index, (start, end, name, _) in enumerate(sounds):
        if start - before >= GAP_SECONDS:
            silent = _during(loudness, before, start).min() <= AUDIBLE
            parts.append(Part(before, start, REST if silent or hum else "small", 1.0, 0))
        before = end
        if name == NOISE and hum:
            name = "M"
        stretched = name in STOPS and end - start > STRETCHED_STOP_SECONDS and index + 1 < len(sounds)
        if stretched and _during(loudness, start + STOP_SECONDS, end).mean() > STRETCHED_STOP_LOUDNESS:
            vowel = LOOKS[sounds[index + 1].name][0]
            parts.append(Part(start + STOP_SECONDS, end, vowel.mouth, vowel.prominence, vowel.opening))
            end = start + STOP_SECONDS
        looks = LOOKS[name]
        for look in looks:
            # Each share is taken of what is left. So the last part of a glide ends before the sound does: faces that
            # were judged with that keep it (Character.holds_glides).
            part_end = end if holds_glides and look is looks[-1] else start + look.share * (end - start)
            parts.append(Part(start, part_end, look.mouth, look.prominence, look.opening))
            if look.share < 1:
                start += look.share * (end - start)
    parts.append(Part(before, len(loudness) * STEP_SECONDS + 1, REST, 1.0, 0))
    return parts


def _open_mouth(opening: float) -> str:
    """The drawing for a mouth that is open this wide."""
    return OPEN_MOUTHS[int(np.searchsorted(OPENING_LIMITS, opening))]


def _candidates(step: int, parts: Sequence[Part], loudness: float, mouth_opening: float) -> Candidates:
    """The mouths of a step and their scores. mouth_opening: the mood's."""
    seconds: dict[str, float] = {}
    scores: dict[str, float] = {}
    for part in parts:
        step_end = (step + 1) * STEP_SECONDS + EDGE_SECONDS
        together = min(part.end, step_end) - max(part.start, step * STEP_SECONDS - EDGE_SECONDS)
        if together <= 0:
            continue
        mouth = part.mouth
        if mouth == OPEN:
            mouth = _open_mouth(part.opening * (LEAST_OPENING + OPENING_BY_LOUDNESS * loudness) * mouth_opening)
        seconds[mouth] = seconds.get(mouth, 0) + together
        scores[mouth] = max(scores.get(mouth, part.prominence), part.prominence)
    for mouth in scores:
        scores[mouth] *= min(1, seconds[mouth] / (QUICK_SECONDS if mouth in QUICKLY_SEEN else USUAL_SECONDS))
    return Candidates(seconds, scores)


def _best(scores: dict[str, float]) -> str:
    """The mouth with the highest score; the first one of several."""
    return max(scores, key=scores.__getitem__)


def _show_what_must_be_seen(
    mouths: list[str], sounds: Sequence[Sound], steps: Sequence[Candidates], loudness: np.ndarray
) -> None:
    """Shows lips that meet and teeth on the lip, and opens lips that stay shut too long."""
    for sound in sounds:
        mouth = LOOKS[sound.name][0].mouth
        first = max(0, int((sound.start - EDGE_SECONDS) / STEP_SECONDS))
        last = min(len(mouths), int((sound.end + EDGE_SECONDS) / STEP_SECONDS) + 1)
        near = [step for step in range(first, last) if mouth in steps[step].seconds]
        if mouth in MUST_BE_SEEN and near and not any(mouths[step] == mouth for step in near):
            longest = max(near, key=lambda step: steps[step].seconds[mouth])
            if steps[longest].seconds[mouth] >= LEAST_SECONDS and mouths[longest] not in MUST_BE_SEEN:
                mouths[longest] = mouth
        if mouth != CLOSED:
            continue
        shut = [step for step in near if mouths[step] == CLOSED and loudness[step] > AUDIBLE]
        if len(shut) > 1 and sound.end - sound.start < (LONG_M_SECONDS if sound.name == "M" else LONG_STOP_SECONDS):
            _keep_one_shut(mouths, shut, steps, loudness)


def _keep_one_shut(
    mouths: list[str], shut: Sequence[int], steps: Sequence[Candidates], loudness: np.ndarray
) -> None:
    """Leaves the lips shut in the best one of these steps, and opens them in the others."""
    kept = max(shut, key=lambda step: steps[step].seconds[CLOSED] - LOUD_PENALTY * loudness[step])
    for step in shut:
        if step == kept:
            continue
        others = {mouth: score for mouth, score in steps[step].scores.items() if mouth not in (CLOSED, REST)}
        if others:
            mouths[step] = _best(others)
        elif step < kept and step and mouths[step - 1] != CLOSED:
            mouths[step] = mouths[step - 1]
        elif step > kept and step + 1 < len(mouths) and mouths[step + 1] != CLOSED:
            mouths[step] = mouths[step + 1]
        else:
            mouths[step] = "small"


def _laughing_mouth(loudness: float) -> str:
    """The mouth of somebody who laughs: open wide with every "ha", and not shut between them."""
    if loudness > LAUGH_BIG:
        return "big"
    return "wide" if loudness > LAUGH_WIDE else "half"


def mouths_of(
    sounds: Sequence[Sound], loudness: np.ndarray, moods: Sequence[str], script: Script,
    holds_glides: bool | None = None,
) -> list[str]:
    """The mouth in every step. moods: the mood in every step; it decides how far he opens his mouth.

    holds_glides replaces the rule of the character, for comparing the two.
    """
    character = script.character
    parts = _parts_of(sounds, loudness, character.holds_glides if holds_glides is None else holds_glides)
    steps = []
    mouths: list[str] = []
    for step, mood in enumerate(moods):
        candidates = _candidates(step, parts, loudness[step], character.moods[mood].mouth_opening)
        steps.append(candidates)
        if candidates.scores:
            best = _best(candidates.scores)
            mouths.append(CLOSED if best == REST else best)
        else:
            mouths.append(mouths[-1] if mouths else CLOSED)
    _show_what_must_be_seen(mouths, sounds, steps, loudness)
    for step, mood in enumerate(moods):
        if mood == LAUGH:
            mouths[step] = _laughing_mouth(loudness[step])
    return mouths
