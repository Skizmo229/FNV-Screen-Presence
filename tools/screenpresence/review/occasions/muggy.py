# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""When Muggy says his lines."""
from __future__ import annotations

from ...faces.characters.muggy import MUGGY
from ...fnv.dialogue import Quest, Topic
from ..face_review import FaceReview, MouthPart, Occasion, Part, face_page, what_you_say
from ..page_data import Accent, Tab

MUTTERING = "NVDLC03SinkMuggyBarks"         # how the names of the topics begin that nobody asks him about
CHEERING = "NVDLC03HQBuddiesCheer"


def _occasion_of(_quest: Quest, topic: Topic) -> Occasion:
    """He greets, answers, or talks to himself."""
    if topic.editor_id == "GREETING":
        return Occasion("hello", "He greets you")
    if topic.editor_id == CHEERING:
        return Occasion("alone", "All of the Sink cheers")
    if topic.editor_id.startswith(MUTTERING):
        return Occasion("alone", "")
    return Occasion("talk", what_you_say(topic))


MUGGY_REVIEW = FaceReview(
    character=MUGGY,
    page=face_page(
        MUGGY,
        "Muggy",
        Accent("#7a4a1e", "#ffffff", "#e0b080", "#241405"),
        (
            Tab("hello", "He greets you"),
            Tab("talk", "Talking to him"),
            Tab("alone", "To himself"),
        ),
    ),
    filmed=Part(760, 138, 78),
    mood_part=Part(456, 366, 350),
    mouth=MouthPart(0.35, 0.5, 0.4),
    occasion_of=_occasion_of,
    noises={"14421_1": "(cheering)"},
)
