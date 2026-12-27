# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""When Jane says her lines."""
from __future__ import annotations

from ...faces.characters.jane import JANE
from ...fnv.dialogue import Quest, Topic
from ..face_review import FaceReview, MouthPart, Occasion, Part, face_page, what_you_say
from ..page_data import Accent, Tab

TAB_OF_TOPIC = {
    "GREETING": "greet",
    "MarilynJaneWhoAreYou": "about",
    "MarilynJaneSecuritrons": "about",
    "MarilynJaneVegas": "vegas",
    "MarilynJaneLucky38": "vegas",
    "MarilynJaneHouse": "vegas",
    "MarilynJaneSnowglobes": "globes",
    "MarilynJaneAttack": "fight",
    **dict.fromkeys([f"VDialogueLucky38PenthouseLucky38JaneTopic00{number}" for number in range(2, 7)], "about"),
    **dict.fromkeys([f"VDialogueLucky38PenthouseLucky38JaneTopic00{number}" for number in range(7, 10)], "vegas"),
}
FIRST_MEETING = "11a9e7_1"
LATER_GREETINGS = ("1560f9_1", "1560fa_1", "1560fb_1", "1560fc_1", "1560fd_1", "1560fe_1", "1560ff_1", "156100_1")


def _occasion_of(_quest: Quest, topic: Topic) -> Occasion:
    """Every topic of hers is known by name."""
    return Occasion(TAB_OF_TOPIC[topic.editor_id], what_you_say(topic))


JANE_REVIEW = FaceReview(
    character=JANE,
    page=face_page(
        JANE,
        "Jane",
        Accent("#6a3f86", "#ffffff", "#cda8ea", "#1d0f29"),
        (
            Tab("greet", "She greets you"),
            Tab("about", "About her"),
            Tab("vegas", "About New Vegas"),
            Tab("globes", "Snow globes"),
            Tab("fight", "You made them angry"),
        ),
    ),
    filmed=Part(760, 132, 74),
    mood_part=Part(440, 284, 286),
    mouth=MouthPart(0.3, 0.52, 0.4),
    occasion_of=_occasion_of,
    cues={
        FIRST_MEETING: "The first times you meet",
        "1547e3_1": "You made Mr. House angry",
        **dict.fromkeys(LATER_GREETINGS, "Later in the story"),
    },
    first=(FIRST_MEETING,),
)
