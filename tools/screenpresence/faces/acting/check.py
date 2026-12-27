# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Checks the moods of a face against the script, and counts how often each mouth and mood is used.

usage: python -m screenpresence.faces.acting.check <face> [--approve <line> ...]

It says which lines have no moods, which moods belong to no line, and which approved lines act differently now. A word
in moods.txt that a line doesn't have stops it with an error. A mouth that is never used was drawn for nothing.

--approve writes down that lines are good as they act now, for example after a mood of theirs was changed on purpose.
"""
from __future__ import annotations

import argparse
from collections import Counter
from collections.abc import Sequence

from ..characters import CHARACTERS, SPEAKING
from .approval import approve, changed_lines
from .character import Character
from .directions import marks_of
from .lines import read_lines
from .performance import perform
from .script import read_script
from .vocabulary import MOUTHS
from .word_times import word_times


def report(character: Character) -> list[str]:
    """What there is to say about a face, line by line."""
    script = read_script(character)
    lines = read_lines(character)
    ids = {line.id for line in lines}
    words = known = 0
    mouths: Counter[str] = Counter()
    moods: Counter[str] = Counter()
    for line in lines:
        times = word_times(line, script)
        words += len(times.words)
        known += times.known
        mouths.update(step.mouth for step in perform(line, script))
        moods.update(mark.name for mark in marks_of(line, script))
    drawings = sum(mouths.values())
    shares = ", ".join(f"{mouth} {count / drawings:.1%}" for mouth, count in mouths.most_common())
    return [
        f"{len(lines)} lines, {sum(line.seconds for line in lines) / 60:.1f} minutes",
        f"without moods: {sorted(ids - set(script.directions)) or 'none'}",
        f"moods for lines that this face doesn't have: {sorted(set(script.directions) - ids) or 'none'}",
        f"approved, but different now: {changed_lines(character) or 'none'}",
        f"the time of {known} of {words} words is known",
        f"mouths: {shares}; never used: {[mouth for mouth in MOUTHS if not mouths[mouth]] or 'none'}",
        "moods and gestures: " + ", ".join(f"{name} {count}" for name, count in moods.most_common()),
    ]


def main(arguments: Sequence[str] | None = None) -> None:
    """The program. arguments: those behind its name, if they don't come from the command line."""
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("face", choices=SPEAKING)
    parser.add_argument("--approve", nargs="+", metavar="LINE", default=(), help="lines that are good as they act now")
    args = parser.parse_args(arguments)
    if args.approve:
        approve(CHARACTERS[args.face], args.approve)
    print("\n".join(report(CHARACTERS[args.face])))


if __name__ == "__main__":
    main()
