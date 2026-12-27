# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""When the eyes shut: the game's blinks from the lip file, without those that would look wrong."""
from __future__ import annotations

from collections.abc import Collection, Sequence

import numpy as np

from .lip_file import BLINK, LipFile
from .plan import Plan
from .runs import runs_of

HALF_SHUT, SHUT = 0.25, 0.65        # from which value of the lip file on the lids are drawn half shut, or shut
WIDE_MOUTHS = ("wide", "big")

DAWN_BLINK = (0.5, 1, 1, 0.5)       # the blink with which something dawns on him; its second step is the first new look
NO_BLINK_BEFORE_DAWN, NO_BLINK_AFTER_DAWN = 5, 9     # steps around it without another blink


def blinks_of(
    lip: LipFile, plan: Plan, mouths: Sequence[str], mouths_before_correction: Sequence[str], left_out: Collection[int]
) -> np.ndarray:
    """How far the eyes are shut in every step, from 0 to 1.

    A blink over a wide open mouth is left out: it looks like laughing. It is also left out if the mouth was wide before
    better_lips.json changed it, because correcting a mouth must not change anything else. left_out: the first steps of
    blinks that were taken out by hand.
    """
    count = len(mouths)
    blinks = np.zeros(count)
    for step in range(count):
        frames = lip.during(step)
        blinks[step] = frames[:, BLINK].max() if len(frames) else 0
    for run in runs_of(blinks > HALF_SHUT):
        wide = any(mouths[step] in WIDE_MOUTHS or mouths_before_correction[step] in WIDE_MOUTHS for step in run)
        if wide or run.start in left_out:
            blinks[run.start:run.stop] = 0
    for dawn in plan.dawning:
        blinks[max(0, dawn - NO_BLINK_BEFORE_DAWN):dawn + NO_BLINK_AFTER_DAWN] = 0
        for step, value in enumerate(DAWN_BLINK, dawn - 1):
            if 0 <= step < count:
                blinks[step] = value
    return blinks
