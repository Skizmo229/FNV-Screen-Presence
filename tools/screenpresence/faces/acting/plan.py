# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Which mood a face has in every step of a line, and where the gestures are.

A mood holds until the next one starts, also through pauses: a face that changes while nothing is said seems to know the
next sentence before it comes. For the same reason nothing changes at the start before the voice can be heard.
"""
from __future__ import annotations

from dataclasses import dataclass, field

import numpy as np

from .directions import Mark, Start, marks_of
from .lines import Line
from .loudness import AUDIBLE
from .script import Script
from .vocabulary import GLANCES, STEP_SECONDS

AHEAD_OF_WORD_SECONDS = 0.1     # within a sentence the face changes this much before the word, so it's there in time
GLANCE_STEPS = 9
WINK_STEPS = 5
NOD = (1.5, 4.5, 5.5, 3, 0.5, -1.2, -0.6)   # how far down the head is in each step of a nod
LAUGH = "laugh"
MOVES_LATE_STEPS = 2            # so long the head stays where it was when a new section starts


@dataclass
class Plan:
    """What a face does in the steps of one line."""

    voice_starts: int           # the first step in which something can be heard
    moods: list[str] = field(default_factory=list)          # for every step
    glances: dict[int, str] = field(default_factory=dict)   # {step: where he looks}
    winks: set[int] = field(default_factory=set)            # steps
    nods: np.ndarray = field(default_factory=lambda: np.zeros(0))   # for every step: how far down
    head_waits: set[int] = field(default_factory=set)       # steps in which the head keeps its place from before
    dawning: set[int] = field(default_factory=set)          # steps in which something dawns on him


def _step_of(mark: Mark) -> int:
    """The step in which a mood or gesture starts."""
    if mark.start is Start.IN_SENTENCE:
        return max(0, int((mark.seconds - AHEAD_OF_WORD_SECONDS) / STEP_SECONDS))
    return int(round(mark.seconds / STEP_SECONDS))


def _start(plan: Plan, mark: Mark, step: int) -> None:
    """Enters a gesture into the plan, or what goes with the start of a mood."""
    if mark.name == "nod":
        plan.nods[step + 1:step + 1 + len(NOD)] += NOD
    elif mark.name == "wink":
        plan.winks.update(range(step, step + WINK_STEPS))
    elif mark.name in GLANCES:
        plan.glances.update(dict.fromkeys(range(step, step + GLANCE_STEPS), mark.name))
    elif mark.start is Start.IN_SILENCE:
        plan.dawning.add(step)
    elif mark.start is Start.NEW_SECTION:
        plan.head_waits.update(range(step, step + MOVES_LATE_STEPS))


def _end_laughs(moods: list[str], loudness: np.ndarray, mood_after: str) -> None:
    """Ends every laugh where it can't be heard any more: nobody laughs with a wide open mouth and no sound."""
    heard = False
    for step in reversed(range(len(moods))):
        laughs = moods[step] == LAUGH
        heard = laughs and (heard or loudness[step] > AUDIBLE)
        if laughs and not heard:
            moods[step] = mood_after if step + 1 == len(moods) else moods[step + 1]


def make_plan(line: Line, script: Script, loudness: np.ndarray) -> Plan:
    """Spreads the moods and gestures of a line over its steps."""
    count = len(loudness)
    # "approved" lines were judged good before faces waited for the voice, and keep that timing
    voice_starts = 0 if script.directions_for(line.id).approved else int(np.argmax(loudness > AUDIBLE))
    plan = Plan(voice_starts, nods=np.zeros(count + 2 * len(NOD)))
    if voice_starts:
        plan.head_waits.update(range(voice_starts, voice_starts + MOVES_LATE_STEPS))
    starting: dict[int, list[Mark]] = {}
    for mark in marks_of(line, script):
        starting.setdefault(_step_of(mark), []).append(mark)
    mood = script.character.calm_mood
    for step in range(count):
        for mark in starting.get(step, ()):
            _start(plan, mark, step)
            if mark.name in script.character.moods:
                mood = mark.name
        plan.moods.append(mood)
    _end_laughs(plan.moods, loudness, script.character.mood_after_laugh)
    return plan
