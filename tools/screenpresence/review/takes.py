# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Takes, and what is new since a line was last judged.

A take is one way of acting a line, and a verdict belongs to a take. While a line is acted the same, it keeps its take,
even if the drawings get better, so nobody has to judge it again. When it is acted differently it gets a new take, and
the page asks for a new verdict.

A take is named after the acting with which it began. The name stays if the way in which acting is measured
(faces/acting/approval.py) ever changes: then only the second value in takes.json is brought up to date.
"""
from __future__ import annotations

from collections.abc import Mapping
from typing import NamedTuple

from ..json_files import read_json, write_json
from . import workspace_files
from .page_data import CHANGED, NEW, ReviewLine


class Take(NamedTuple):
    """A take, and how the line is acted in it."""

    name: str
    acting: str


def read_takes(who: str) -> dict[str, Take]:
    """The takes of a face, by line."""
    path = workspace_files.memory(who) / workspace_files.TAKES
    return {line: Take(*values) for line, values in read_json(path).items()}


def renewed_takes(known: Mapping[str, Take], acting: Mapping[str, str]) -> dict[str, Take]:
    """The takes for how the lines are acted now: the known ones where nothing has changed, else new ones."""
    takes = dict(known)
    for line, now in acting.items():
        if line not in known or known[line].acting != now:
            takes[line] = Take(now, now)
    return takes


def write_takes(who: str, takes: Mapping[str, Take]) -> None:
    """Remembers the takes."""
    write_json(workspace_files.memory(who) / workspace_files.TAKES, takes)


class Judged(NamedTuple):
    """What somebody saw when they last judged a line."""

    take: str
    version: str


def read_judged(who: str) -> dict[str, Judged]:
    """What was seen of each line that was ever judged."""
    path = workspace_files.memory(who) / workspace_files.JUDGED
    return {line: Judged(*values) for line, values in read_json(path).items()}


def remember_judged(who: str, lines: list[ReviewLine]) -> None:
    """Notes that these lines were judged as they are on the page now."""
    judged = read_judged(who) | {line.id: Judged(line.take, line.version) for line in lines}
    write_json(workspace_files.memory(who) / workspace_files.JUDGED, judged)


def news_of(line: str, take: str, version: str, judged: Mapping[str, Judged]) -> str:
    """NEW, CHANGED or nothing. As long as nothing was judged at all, there is no point in marking everything."""
    if not judged:
        return ""
    seen = judged.get(line)
    if seen is None or seen.take != take:
        return NEW
    return "" if seen.version == version else CHANGED
