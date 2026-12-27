# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Packs the lines of a face: the last part of a ScreenPresence_<Name>.dat, after the drawings.

How many lines there are (uint32), and then each line, followed by its steps (docs/FACE-FILES.md):

    Line    char[80] name of the voice file, lower case, without extension; float seconds; uint32 number of steps
    Step    uint8 mouth: its place in MOUTHS, plus 16 without the smile
            uint8 eyes: their place in the character's eyes
            int8 left brow up, left brow turn, right brow up, right brow turn
            uint8 waits; uint8 unused
            float head lean in degrees, right, down

Numbers are little-endian. The plugin plays a line when the game plays the voice file of that name.
"""
from __future__ import annotations

import struct
from collections.abc import Sequence

from ...packaging import NotReady
from ..acting.approval import changed_lines
from ..acting.character import Character
from ..acting.lines import read_lines
from ..acting.performance import perform
from ..acting.script import read_script
from ..acting.vocabulary import MOUTHS, Step

NAME_SIZE = 80              # with at least one zero at the end
WITHOUT_SMILE = len(MOUTHS)

COUNT = struct.Struct("<I")
LINE = struct.Struct(f"<{NAME_SIZE}sfI")
STEP = struct.Struct("<BB4bBx3f")


def _pack_step(step: Step, eye_names: Sequence[str]) -> bytes:
    """One step."""
    return STEP.pack(
        MOUTHS.index(step.mouth) + (0 if step.smile else WITHOUT_SMILE),
        eye_names.index(step.eyes),
        *step.left_brow,
        *step.right_brow,
        step.waits,
        step.head.lean_deg,
        step.head.right,
        step.head.down,
    )


def _pack_line(name: str, seconds: float, steps: Sequence[Step], eye_names: Sequence[str]) -> bytes:
    """One line with its steps."""
    encoded = name.encode()
    if len(encoded) >= NAME_SIZE:
        raise ValueError(f"the file name {name} is too long for the face file")
    return LINE.pack(encoded, seconds, len(steps)) + b"".join(_pack_step(step, eye_names) for step in steps)


def pack_lines(character: Character) -> bytes:
    """All lines of a face, and those that a mod plays under other names once more under these."""
    script = read_script(character)
    eye_names = list(character.eyes)
    by_name = {line.name: (line, perform(line, script)) for line in read_lines(character)}
    for alias, original in character.aliases.items():
        if alias in by_name:
            raise ValueError(f"{character.name} has a line {alias} of its own")
        by_name[alias] = by_name[original]
    lines = [_pack_line(name, line.seconds, steps, eye_names) for name, (line, steps) in by_name.items()]
    return COUNT.pack(len(lines)) + b"".join(lines)


def check_approved(character: Character) -> None:
    """Stops with an error if a line that was judged good acts differently now."""
    changed = changed_lines(character)
    if changed:
        raise NotReady(
            f"{character.name}: these approved lines would act differently now: {', '.join(changed)}. If that's right, "
            f"in the folder tools: python -m screenpresence.faces.acting.check {character.name} --approve <line> ..."
        )
