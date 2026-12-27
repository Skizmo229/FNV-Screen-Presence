# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Puts a performance together: what a face does in every step of a line.

    moods and gestures      moods.txt, spread over the steps by plan.py
    mouths                  the sounds (mouths.py), with single drawings corrected by hand
    blinks, small moves     the game's lip file
    emphasis                the loudest moments lift the brows and nod the head a little

A step is one drawing. A brow may not jump from one to the next, and the head follows softly. How far everything moves
was chosen by eye.
"""
from __future__ import annotations

from collections.abc import Sequence

import numpy as np

from .blinks import HALF_SHUT, SHUT, blinks_of
from .lines import Line
from .lip_file import HEAD_LEAN, HEAD_NOD, HEAD_TURN, RAISED_BROWS, LipFile, read_lip_file
from .loudness import step_loudness
from .mouths import mouths_of
from .noises import perform_noise
from .plan import Plan, make_plan
from .script import BetterLips, Script
from .vocabulary import (
    BROW_TURNS, HIGHEST_BROW, LOWEST_BROW, SECONDS_AFTER_LINE, STEP_SECONDS, Brow, Head, Mood, Step,
)

EMPHASIS_LOUDNESS = 0.86        # louder than this, a peak of the voice counts as emphasis
EMPHASIS_DISTANCE = 8           # steps that must be between two of them
EMPHASIS = (1, 1, 0.5)          # how it fades

GAME_LIFT_FULL = 0.45           # the value of the lip file that lifts the brows all the way
GAME_LIFT, EMPHASIS_LIFT = 5, 3     # how far the lip file and an emphasis lift them
BROW_SPEED, BROW_TURN_SPEED = 4, 1  # how far a brow moves in a step, at most

GAME_HEAD_RIGHT, GAME_HEAD_DOWN = 2.0, 2.5     # how far the head moves for a degree that the game turns or nods it
EMPHASIS_NOD = 1.3
HEAD_SMOOTHING = (0.1, 0.25, 0.3, 0.25, 0.1)    # the head's place is an average over so many steps
FARTHEST_NOD, MOST_LEAN_DEG = 10, 3             # limits of the head: up and down, and to each side

NO_HALF_BLINK = ("wide", "wink", "shut")        # eyes that change to or from these don't blink on the way


def _correct(mouths: Sequence[str], corrections: Sequence[BetterLips]) -> list[str]:
    """The mouths with those of better_lips.json in their places."""
    corrected = list(mouths)
    for first_step, better in corrections:
        corrected[first_step:first_step + len(better)] = better[:max(0, len(mouths) - first_step)]
    return corrected


def _emphasis(loudness: np.ndarray) -> np.ndarray:
    """How much each step belongs to one of the loudest moments, from 0 to 1."""
    count = len(loudness)
    emphasis = np.zeros(count)
    last = -EMPHASIS_DISTANCE - 1
    for step in range(1, count - 1):
        loud = loudness[step]
        is_peak = loud >= loudness[step - 1] and loud > loudness[step + 1] - 1e-9
        if loud > EMPHASIS_LOUDNESS and is_peak and step - last > EMPHASIS_DISTANCE:
            emphasis[step:step + len(EMPHASIS)] = EMPHASIS[:count - step]
            last = step
    return emphasis


def _eyes(plan: Plan, moods: Sequence[Mood], blinks: np.ndarray) -> list[str]:
    """The eyes in every step: the mood's, a glance, a wink, a blink; and a half blink when they change."""
    eyes = []
    before = "open"
    for step, mood in enumerate(moods):
        if step < plan.voice_starts:
            eyes.append("open")
            continue
        look = "wink" if step in plan.winks else plan.glances.get(step, mood.eyes)
        if look == "left" and mood.eyes == "lazy":
            look = "lazy left"
        drawn = look
        if look not in ("shut", "wink") and blinks[step] > HALF_SHUT:
            drawn = "shut" if blinks[step] > SHUT else "half"
        elif step and look != before and look not in NO_HALF_BLINK and before not in NO_HALF_BLINK:
            drawn = "half"
        before = look
        eyes.append(drawn)
    return eyes


def _brows(wanted: Sequence[Brow], lip: LipFile, emphasis: np.ndarray, voice_starts: int) -> list[Brow]:
    """One brow in every step: the mood's place, plus what the game wants, plus the emphasis. It never jumps."""
    brows = []
    up, turn = 0, 0
    for step, brow in enumerate(wanted):
        if step >= voice_starts:
            raised = float(lip.average(step)[RAISED_BROWS].mean())
            lift = min(raised / GAME_LIFT_FULL, 1) * GAME_LIFT + EMPHASIS_LIFT * emphasis[step]
            up += int(np.clip(round(brow.up + lift) - up, -BROW_SPEED, BROW_SPEED))
            turn += int(np.clip(brow.turn - turn, -BROW_TURN_SPEED, BROW_TURN_SPEED))
        brows.append(Brow(
            min(max(up, LOWEST_BROW), HIGHEST_BROW),
            min(max(turn, BROW_TURNS[0]), BROW_TURNS[-1]),
        ))
    return brows


def _wanted_heads(plan: Plan, moods: Sequence[Mood]) -> list[Head]:
    """Where each mood wants the head.

    The head is smoothed over five steps, so it would set off two steps too early. Where a new section starts, and
    where the voice starts, it therefore waits for two steps.
    """
    heads = [mood.head for mood in moods]
    for step in sorted(plan.head_waits):
        if step < len(heads):
            heads[step] = heads[step - 1] if step > plan.voice_starts else Head()
    return heads


def _smooth(track: Sequence[float]) -> np.ndarray:
    """A track of the head, evened out. Before the line it is 0, after it as at its end."""
    padded = np.r_[0, 0, track, track[-1], track[-1]]
    return np.convolve(padded, HEAD_SMOOTHING, "valid")


def _heads(plan: Plan, moods: Sequence[Mood], lip: LipFile, emphasis: np.ndarray) -> list[Head]:
    """The head in every step: the mood's place and the game's movements, smoothed; then nods and laughs as they are."""
    leans, rights, downs, shakes = [], [], [], []
    for step, wanted in enumerate(_wanted_heads(plan, moods)):
        if step < plan.voice_starts:
            for track in (leans, rights, downs, shakes):
                track.append(0.0)
            continue
        game = lip.average(step)
        leans.append(float(np.degrees(game[HEAD_LEAN])) + wanted.lean_deg)
        rights.append(float(np.degrees(game[HEAD_TURN])) * GAME_HEAD_RIGHT + wanted.right)
        down = float(np.degrees(game[HEAD_NOD])) * GAME_HEAD_DOWN + wanted.down + EMPHASIS_NOD * emphasis[step]
        downs.append(down)
        shakes.append(moods[step].shake * (1 if step % 2 else -1) + plan.nods[step])
    return [
        Head(
            float(right),
            float(np.clip(float(down) + shake, -FARTHEST_NOD, FARTHEST_NOD)),
            float(np.clip(float(lean), -MOST_LEAN_DEG, MOST_LEAN_DEG)),
        )
        for right, down, lean, shake in zip(_smooth(rights), _smooth(downs), _smooth(leans), shakes)
    ]


def perform(line: Line, script: Script, with_lips: bool = True) -> list[Step]:
    """What the face does in this line and a little after it, step by step.

    with_lips=False leaves out the blinks, which depend on the mouth: only how he acts.
    """
    character = script.character
    if not character.has_words:
        return perform_noise(line)
    if line.lip is None:
        raise ValueError(f"{line.name} has no lip file")
    lip = read_lip_file(line.lip)
    loudness = step_loudness(line.samples, int((line.seconds + SECONDS_AFTER_LINE) / STEP_SECONDS))
    plan = make_plan(line, script, loudness)
    moods = [character.moods[name] for name in plan.moods]

    mouths_from_sounds = mouths_of(script.sounds_of(line.id), loudness, plan.moods, script)
    mouths = _correct(mouths_from_sounds, script.better_lips.get(line.id, ()))
    if with_lips:
        blinks = blinks_of(lip, plan, mouths, mouths_from_sounds, script.left_out_blinks.get(line.id, ()))
    else:
        blinks = np.zeros(len(loudness))
    emphasis = _emphasis(loudness)
    eyes = _eyes(plan, moods, blinks)
    left_brows = _brows([mood.left_brow for mood in moods], lip, emphasis, plan.voice_starts)
    right_brows = _brows([mood.right_brow for mood in moods], lip, emphasis, plan.voice_starts)
    heads = _heads(plan, moods, lip, emphasis)
    steps = []
    for step, mood in enumerate(moods):
        if step < plan.voice_starts:
            steps.append(Step(smile=character.waits_smiling, head=heads[step], waits=True))
        else:
            steps.append(Step(mouths[step], mood.smile, eyes[step], left_brows[step], right_brows[step], heads[step]))
    return steps
