# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""When Marilyn says her lines. The topics are those of the mod "Marilyn Vanilla Restoration - Improved", and of
"Trooper's Uncut Merge", where the last one is her goodbye."""
from __future__ import annotations

from collections.abc import Mapping, Sequence

from ...faces.acting.lines import Line
from ...faces.acting.script import Script
from ...faces.characters.marilyn import MARILYN
from ...fnv.dialogue import Quest, Topic
from ..face_review import YOU_SAY, FaceReview, MouthPart, Occasion, Part, face_page
from ..page_data import Accent, Tab

TABS_OF_TOPICS = {
    "greet": ("GREETING", "MarilynBye"),
    "about": ("MarilynTopic01", "MarilynTopic05", "MarilynTopic06", "MarilynTopic07", "MarilynTopic08", "MarilynTopic09"),
    "vegas": ("MarilynTopic02", "MarilynTopic03", "MarilynTopic04", "MarilynTopic11"),
    "other": ("MarilynTopic10", "MarilynTopic12"),
    "fight": ("MarilynJaneAttack",),
}
TAB_OF_TOPIC = {topic: tab for tab, topics in TABS_OF_TOPICS.items() for topic in topics}


def _occasion_of(_quest: Quest, topic: Topic) -> Occasion:
    """Every topic of hers is known by name. What the player says is written beside each answer, not in the topic."""
    return Occasion(TAB_OF_TOPIC[topic.editor_id], YOU_SAY)


HER_GOODBYE = "81c_1"


def _tabs(_lines: Sequence[Line], _script: Script) -> Mapping[str, str]:
    """In the other mod something else has that topic."""
    return {HER_GOODBYE: "greet"}


MARILYN_REVIEW = FaceReview(
    character=MARILYN,
    page=face_page(
        MARILYN,
        "Marilyn",
        Accent("#8a5a1f", "#ffffff", "#ecc98d", "#2b1a05"),
        (
            Tab("greet", "Hello and goodbye"),
            Tab("about", "About her"),
            Tab("vegas", "About New Vegas"),
            Tab("other", "Other lines"),
            Tab("fight", "You made them angry"),
        ),
    ),
    filmed=Part(760, 136, 132),
    mood_part=Part(400, 316, 344),
    mouth=MouthPart(0.3, 0.45, 0.4),
    occasion_of=_occasion_of,
    tabs=_tabs,
    cues={
        "10b0_1": "You speak to her", "81e_1": "You speak to her", HER_GOODBYE: "You say goodbye",
        "dba_1": "You made Mr. House angry",
    },
)
