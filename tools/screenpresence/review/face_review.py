# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""What has to be known about a drawn face to show its lines on a page.

A FaceReview only describes; review/occasions has one for each face, and drawn_lines.py makes the lines from it.
"""
from __future__ import annotations

import re
from collections.abc import Callable, Mapping, Sequence
from dataclasses import dataclass, field
from typing import NamedTuple

from ..faces.acting.character import Character
from ..faces.acting.lines import Line
from ..faces.acting.script import Script
from ..faces.acting.vocabulary import STEP_SECONDS
from ..fnv.dialogue import Quest, Topic
from .page_data import Accent, Page, Tab

STAGE_DIRECTIONS = re.compile(r"\{[^}]*\}")
YOU_SAY = "You: "


class Occasion(NamedTuple):
    """When a line is said: its tab on the page, and what it answers or what has just happened."""

    tab: str
    cue: str


class Part(NamedTuple):
    """A square part of a drawing, which is 1024 x 1024."""

    size: int
    left: int
    top: int


class MouthPart(NamedTuple):
    """Where the mouth is in a film, in parts of its size: left, top, and how large the square around it is."""

    left: float
    top: float
    size: float


TabTable = Callable[[Sequence[Line], Script], Mapping[str, str]]


def no_table(_lines: Sequence[Line], _script: Script) -> Mapping[str, str]:
    """The TabTable of a face whose topics tell the tab of every line."""
    return {}


@dataclass(frozen=True)
class FaceReview:
    """A face whose lines are judged."""

    character: Character
    page: Page
    filmed: Part                    # the part of the robot's screen that the films show
    mood_part: Part                 # the face alone, for the small pictures of its moods
    mouth: MouthPart
    occasion_of: Callable[[Quest, Topic], Occasion]
    tabs: TabTable = no_table       # {line: its tab} for lines whose topic doesn't tell it
    cues: Mapping[str, str] = field(default_factory=dict)       # the same for what they answer
    noises: Mapping[str, str] = field(default_factory=dict)     # what to write for a recording without words
    first: tuple[str, ...] = ()     # lines that come first in their tab
    only: frozenset[str] | None = None      # the lines on the page, if they aren't all
    repeats: str = ""               # the tab of recordings with the words and moods of other ones


def face_page(character: Character, title: str, accent: Accent, tabs: tuple[Tab, ...]) -> Page:
    """The page of a drawn face."""
    return Page(
        who=character.name,
        title=title,
        accent=accent,
        tabs=tabs,
        step_s=STEP_SECONDS,
        picture_ratio="1",
        lane_hint="The moods of this line. Click to go to a moment.",
        moods=tuple(character.moods),
    )


def what_you_say(topic: Topic) -> str:
    """The player's words that a topic stands for. A topic that isn't a question has its own name as text."""
    text = topic.text.strip()
    if text == topic.editor_id:
        return ""
    return YOU_SAY + STAGE_DIRECTIONS.sub("", text).strip()
