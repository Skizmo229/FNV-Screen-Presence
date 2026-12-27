# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Takes the verdicts of a page into the workspace: what was judged right is kept, and what needs work is listed.

A verdict counts for the take that was watched. So this goes by the page as it was built last, not by how the lines are
acted meanwhile: if somebody has changed a line since, the export of the face will refuse it, which is right.
"""
from __future__ import annotations

from collections.abc import Sequence
from dataclasses import dataclass, field
from pathlib import Path

from ..faces.characters import CHARACTERS
from ..json_files import read_json, write_json
from ..packaging import NotReady
from . import takes
from .notes import NEEDS_FIX, RIGHT, SMALL_FLAW, Note, Notes, parse_notes
from .occasions.house import WHO as HOUSE
from .page_data import ReviewLine, parse_lines
from .workspace_files import APPROVED, NOTES, SITES, memory

SHOWN_LETTERS = 70          # of a line's text


@dataclass
class Verdicts:
    """The lines of a page by what was said about them."""

    right: list[ReviewLine] = field(default_factory=list)
    small_flaw: list[ReviewLine] = field(default_factory=list)
    needs_fix: list[ReviewLine] = field(default_factory=list)
    other_version: list[ReviewLine] = field(default_factory=list)       # the one that isn't in the game was chosen
    not_judged: list[ReviewLine] = field(default_factory=list)

    @property
    def judged(self) -> list[ReviewLine]:
        """Every line that somebody has judged as it is on the page."""
        return self.right + self.small_flaw + self.needs_fix + self.other_version


def sort_by_verdict(lines: Sequence[ReviewLine], notes: Notes) -> Verdicts:
    """Finds out what was said about each line.

    A line with the words and moods of another one is right when that one is, unless it has a verdict of its own.
    """
    note_of = {line.id: notes.by_id.get(line.note_id, Note()) for line in lines}
    verdicts = Verdicts()
    places = {RIGHT: verdicts.right, SMALL_FLAW: verdicts.small_flaw, NEEDS_FIX: verdicts.needs_fix}
    for line in lines:
        note = note_of[line.id]
        choice = note.choice
        if not choice and line.same_as in note_of and note_of[line.same_as].choice == RIGHT:
            choice = RIGHT
        if choice == RIGHT and line.pair and note.version != line.pair.current:
            verdicts.other_version.append(line)
        else:
            places.get(choice, verdicts.not_judged).append(line)
    return verdicts


def _approve_face(who: str, lines: Sequence[ReviewLine]) -> Path:
    """Remembers how these lines are acted. From now on the face can't be exported if one of them acts differently."""
    path = CHARACTERS[who].workspace_folder / APPROVED
    known = takes.read_takes(who)
    acting = {line.id: known[line.id].acting for line in lines if known[line.id].name == line.take}
    write_json(path, read_json(path) | acting)
    return path


def _approve_house(lines: Sequence[ReviewLine]) -> Path:
    """Remembers from which videos these lines come. `make house` says if an approved line has another one."""
    path = memory(HOUSE) / APPROVED
    write_json(path, read_json(path) | {line.id: line.take for line in lines})
    return path


def _describe(line: ReviewLine, note: Note) -> list[str]:
    """A line and what was written about it."""
    text = line.text if len(line.text) <= SHOWN_LETTERS else line.text[:SHOWN_LETTERS] + "..."
    rows = [f"  {line.number:4}  {line.id}  \"{text}\""]
    rows += [f"            {row}" for row in note.text.splitlines()]
    return rows


def report(verdicts: Verdicts, notes: Notes) -> list[str]:
    """What still needs work, and what was written about the rest."""
    rows = []
    right_with_note = [line for line in verdicts.right if notes.by_id.get(line.note_id, Note()).text]
    for title, lines in (
        ("needs a fix", verdicts.needs_fix),
        ("the other version was chosen", verdicts.other_version),
        ("a small flaw: it can stay, and may be changed", verdicts.small_flaw),
        ("right, with a note", right_with_note),
        ("not judged, with a note", [line for line in verdicts.not_judged if line.note_id in notes.by_id]),
    ):
        if lines:
            rows += ["", f"{title}: {len(lines)}"]
            for line in lines:
                rows += _describe(line, notes.by_id.get(line.note_id, Note()))
    if verdicts.not_judged:
        numbers = ", ".join(str(line.number) for line in verdicts.not_judged)
        rows += ["", f"not judged yet: {len(verdicts.not_judged)} ({numbers})"]
    if notes.general:
        rows += ["", "in general:", *(f"  {row}" for row in notes.general.splitlines())]
    return rows


def _house_report(verdicts: Verdicts) -> list[str]:
    """For Mr. House: which clips can go into the game, and what the rest costs."""
    rows = []
    good_enough = [line.id for line in verdicts.right + verdicts.small_flaw if not line.in_game]
    if good_enough:
        rows += ["", f"can be moved from the folder of new clips into the game's: {', '.join(good_enough)}"]
    speeches = {line.remake.speech: line.remake.credits for line in verdicts.needs_fix if line.remake}
    if speeches:
        named = "1 speech" if len(speeches) == 1 else f"{len(speeches)} speeches"
        rows += ["", f"making {named} again takes about {sum(speeches.values())} credits"]
    return rows


def approve(who: str, notes_path: Path | None = None) -> None:
    """The step "approve"."""
    page = SITES / who / "lines.json"
    path = notes_path or memory(who) / NOTES
    for needed, how in ((page, f"python tools/sp.py review make {who}"), (path, "judge some lines first")):
        if not needed.exists():
            raise NotReady(f"{needed} is missing: {how}")
    lines = parse_lines(page.read_text(encoding="utf-8"))
    notes = parse_notes(read_json(path))
    verdicts = sort_by_verdict(lines, notes)
    target = _approve_house(verdicts.right) if who == HOUSE else _approve_face(who, verdicts.right)
    takes.remember_judged(who, verdicts.judged)
    print(f"{len(verdicts.right)} of {len(lines)} lines are right: {target}")
    print("\n".join(report(verdicts, notes) + (_house_report(verdicts) if who == HOUSE else [])))
