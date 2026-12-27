# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Two versions of a line, to be compared side by side: what they are, and where they differ.

The other version comes from one of two places:

- an older face file: every line that is acted differently there is shown before and after. If the drawings changed as
  well, every line is.
- trials.json: another direction for a line, written as in moods.txt. The game doesn't get it unless it is chosen and
  written into moods.txt. {"10b19f_2": {"moods": "happy; sly @partner", "name": "more sly"}}
"""
from __future__ import annotations

import dataclasses
import hashlib
from collections.abc import Mapping, Sequence
from dataclasses import dataclass
from pathlib import Path

from ..faces.acting.character import Character
from ..faces.acting.lines import Line
from ..faces.acting.script import parse_directions, read_script
from ..faces.acting.vocabulary import STEP_SECONDS
from ..faces.export.lines import pack_lines
from ..json_files import read_json
from ..lips import work_files
from ..packaging import NotReady
from .face_file_lines import FaceFile, different_steps
from .face_review import MouthPart
from .films import LEAD_S
from .page_data import Pair, Stretch, WordStart
from .workspace_files import TRIALS, memory

FIRST, SECOND = "first", "second"
TOGETHER_S = 0.8            # changes that are closer than this are played in one loop
AROUND_S = 0.7              # and so much before and after them
FILM_END_S = 0.02           # a loop ends this long before the film does
MARK_LENGTH = 8
SHOWN_WORDS = 3             # of each place, in a remark
PUNCTUATION = ".,!?;:\"'-"


@dataclass(frozen=True)
class Versions:
    """Both versions of a line. The one in `current` is what the face file for the game has now."""

    left: FaceFile
    right: FaceFile
    first: str                      # what they are called
    second: str
    current: str
    remarks: tuple[str, ...] = ()

    def steps(self, line: Line) -> tuple[bytes, bytes]:
        """How the line is acted in both."""
        return self.left.steps(line.name), self.right.steps(line.name)


def before_and_now(lines: Sequence[Line], older: FaceFile, now: FaceFile) -> dict[str, Versions]:
    """The lines that an older face file has in another way."""
    is_drawn_anew = older.drawings_digest != now.drawings_digest
    both = Versions(older, now, "Before", "Now", SECOND)
    return {
        line.id: both
        for line in lines
        if line.name in older and (is_drawn_anew or older.steps(line.name) != now.steps(line.name))
    }


def trials(character: Character, lines: Sequence[Line], now: FaceFile, folder: Path) -> dict[str, Versions]:
    """The lines in trials.json. The face file with their other versions is written into this folder."""
    entries = read_json(memory(character.name) / TRIALS)
    if not entries:
        return {}
    unknown = set(entries) - {line.id for line in lines}
    if unknown:
        raise NotReady(f"{TRIALS}: {character.name} has no line {', '.join(sorted(unknown))}")
    path = folder / "trials.dat"
    _write_trial_file(character, {line: entry["moods"] for line, entry in entries.items()}, now.path, path)
    tried = FaceFile(path, [line.name for line in lines])
    return {
        line: Versions(now, tried, "As it is", entry.get("name", "On trial"), FIRST, (f"On trial: {entry['moods']}",))
        for line, entry in entries.items()
    }


def _write_trial_file(character: Character, moods: Mapping[str, str], face_file: Path, target: Path) -> None:
    """The face file with other directions for these lines."""
    drawings = face_file.read_bytes().removesuffix(pack_lines(character))
    # What is known about the lines is read once for each Character. A copy of it gets its own, which can be changed.
    copy = dataclasses.replace(character)
    read_script(copy).directions.update({line: parse_directions(text, copy) for line, text in moods.items()})
    target.write_bytes(drawings + pack_lines(copy))


def _changes(steps: Mapping[int, set[str]], everything: bool, seconds: float) -> list[Stretch]:
    """Where two versions differ, in seconds of the film. everything: the drawings differ too."""
    if everything:
        return [Stretch(0.0, round(seconds, 2))]
    changes: list[Stretch] = []
    for step in sorted(steps):
        start_s, end_s = (round(place * STEP_SECONDS + LEAD_S, 2) for place in (step, step + 1))
        if changes and step - 1 in steps:
            changes[-1] = Stretch(changes[-1].start_s, end_s)
        else:
            changes.append(Stretch(start_s, end_s))
    return changes


def loops_around(changes: Sequence[Stretch], seconds: float) -> list[Stretch]:
    """What to play over and over so that every change is seen in its place."""
    joined: list[Stretch] = []
    for change in changes:
        if joined and change.start_s - joined[-1].end_s < TOGETHER_S:
            joined[-1] = Stretch(joined[-1].start_s, change.end_s)
        else:
            joined.append(change)
    return [
        Stretch(round(max(0.0, start_s - AROUND_S), 2), round(min(seconds - FILM_END_S, end_s + AROUND_S), 2))
        for start_s, end_s in joined
    ]


def _count_remarks(steps: Mapping[int, set[str]]) -> list[str]:
    """In how many drawings what differs."""
    counts: dict[str, int] = {}
    for aspects in steps.values():
        for aspect in sorted(aspects):
            counts[aspect] = counts.get(aspect, 0) + 1
    return [f"{name}: {count} drawing{'s' if count > 1 else ''}" for name, count in counts.items()]


def words_during(words: Sequence[WordStart], voice_ends_s: float, stretch: Stretch) -> list[str]:
    """The words that are said in a part of the film, without their punctuation."""
    ends = [word.seconds for word in words[1:]] + [voice_ends_s]
    said = [
        word.word.strip(PUNCTUATION)
        for word, end_s in zip(words, ends)
        if word.seconds < stretch.end_s and end_s > stretch.start_s
    ]
    return [word for word in said if word]


def lip_repairs(character: Character, line_id: str, words: Sequence[WordStart], voice_ends_s: float) -> list[str]:
    """What was wrong with the lips before `sp.py lips repair`, if it was that which changed them."""
    said_of: dict[str, list[str]] = {}
    for first, end, reason in read_json(work_files.repairs_file(character)).get(line_id, ()):
        place = Stretch(first * STEP_SECONDS + LEAD_S, end * STEP_SECONDS + LEAD_S)
        said_of.setdefault(reason, []).extend(words_during(words, voice_ends_s, place)[:SHOWN_WORDS])
    remarks = []
    for reason, said in said_of.items():
        named = ", ".join(f"\u201c{word}\u201d" for word in dict.fromkeys(said))
        remarks.append(f"Before, {f'at {named}: ' if named else ''}{reason}")
    return remarks


def describe_pair(
    character: Character, line: Line, versions: Versions, seconds: float, words: Sequence[WordStart], mouth: MouthPart
) -> Pair:
    """What the page needs to know about two versions of a line."""
    left, right = versions.steps(line)
    steps = different_steps(left, right)
    is_drawn_anew = versions.left.drawings_digest != versions.right.drawings_digest
    changes = _changes(steps, is_drawn_anew, seconds)
    remarks = [*versions.remarks, *_count_remarks(steps)]
    if versions.current == SECOND and any("mouth" in aspects for aspects in steps.values()):
        remarks += lip_repairs(character, line.id, words, LEAD_S + line.seconds)
    if is_drawn_anew:
        remarks.append("the drawings aren't the same")
    digests = versions.left.drawings_digest + versions.right.drawings_digest
    return Pair(
        first=versions.first,
        second=versions.second,
        current=versions.current,
        mark=hashlib.md5(digests.encode() + left + right).hexdigest()[:MARK_LENGTH],
        changes=tuple(changes),
        loops=tuple(loops_around(changes, seconds)),
        remarks=tuple(remarks),
        mouth=tuple(mouth),
    )
