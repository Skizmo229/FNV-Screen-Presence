# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Whether a line still acts as it did when somebody watched it and judged it good.

The workspace's faces/<name>/approved.json holds a fingerprint of each approved line. Whatever changes the acting (a
rule, a mood, a constant) shows here, so an approved line never changes by accident. Somebody who changes one on purpose
approves it again: python -m screenpresence.faces.acting.check <face> --approve <line>.
"""
from __future__ import annotations

import hashlib
import json
from collections.abc import Collection
from pathlib import Path

from ...json_files import read_json, write_json
from .character import Character
from .lines import Line, read_lines
from .performance import perform
from .script import Script, read_script

FINGERPRINT_LENGTH = 8


def _file(character: Character) -> Path:
    """Where the fingerprints of a face are."""
    return character.workspace_folder / "approved.json"


def _read(character: Character) -> dict[str, str]:
    """{line id: fingerprint} of the approved lines."""
    return read_json(_file(character))


def fingerprint(line: Line, script: Script) -> str:
    """A short name for how a line is acted: its moods and movements, but not its lips and blinks."""
    steps = [
        [
            step.smile,
            step.eyes,
            step.left_brow,
            step.right_brow,
            round(step.head.lean_deg, 3),
            round(step.head.right, 3),
            round(step.head.down, 3),
        ]
        for step in perform(line, script, with_lips=False)
    ]
    return hashlib.md5(json.dumps(steps).encode()).hexdigest()[:FINGERPRINT_LENGTH]


def changed_lines(character: Character) -> list[str]:
    """The ids of the approved lines that act differently now."""
    approved = _read(character)
    script = read_script(character)
    return [
        line.id
        for line in read_lines(character)
        if line.id in approved and fingerprint(line, script) != approved[line.id]
    ]


def approve(character: Character, line_ids: Collection[str]) -> None:
    """Writes down that these lines are good as they act now."""
    lines = {line.id: line for line in read_lines(character)}
    unknown = sorted(set(line_ids) - set(lines))
    if unknown:
        raise ValueError(f"{character.name} has no lines {', '.join(unknown)}")
    script = read_script(character)
    approved = _read(character) | {line_id: fingerprint(lines[line_id], script) for line_id in line_ids}
    write_json(_file(character), approved)
