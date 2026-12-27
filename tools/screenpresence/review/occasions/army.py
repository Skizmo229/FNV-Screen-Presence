# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The lines that only the army robots have. All their others are judged on the page of the police."""
from __future__ import annotations

from ...faces.characters.army import ARMY
from ...fnv.dialogue import Quest, Topic
from ..face_review import FaceReview, MouthPart, Occasion, Part, face_page, what_you_say
from ..page_data import Accent, Tab

OWN_LINES = frozenset({"15a0cd_1", "15a0ce_1", "15a0cf_1", "15a0d0_1", "15a0d1_1"})


def _occasion_of(_quest: Quest, topic: Topic) -> Occasion:
    """They say them to General Oliver, at the end of the battle."""
    return Occasion("general", what_you_say(topic))


ARMY_REVIEW = FaceReview(
    character=ARMY,
    page=face_page(
        ARMY,
        "Army",
        Accent("#4f5f1c", "#ffffff", "#c3d47c", "#171c08"),
        (Tab("general", "With General Oliver"),),
    ),
    filmed=Part(780, 123, 72),
    mood_part=Part(620, 176, 250),
    mouth=MouthPart(0.28, 0.5, 0.42),
    occasion_of=_occasion_of,
    only=OWN_LINES,
)
