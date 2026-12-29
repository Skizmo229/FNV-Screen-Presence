# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""On which occasion each line is said, one module for each page: its tabs, and what a line answers.

    victor, jane, marilyn, police, army, yes_man, muggy     the drawn faces
    house                                                   Mr. House
    shouts                                                  what the topics of the game's fights mean

The numbers and names in them are those of the game's dialogue records.
"""
from __future__ import annotations

from ..face_review import FaceReview
from .army import ARMY_REVIEW
from .jane import JANE_REVIEW
from .marilyn import MARILYN_REVIEW
from .muggy import MUGGY_REVIEW
from .police import POLICE_REVIEW
from .victor import VICTOR_REVIEW
from .yes_man import YES_MAN_REVIEW

DRAWN_FACES: dict[str, FaceReview] = {
    review.character.name: review
    for review in (
        VICTOR_REVIEW, JANE_REVIEW, MARILYN_REVIEW, POLICE_REVIEW, ARMY_REVIEW, YES_MAN_REVIEW, MUGGY_REVIEW,
    )
}
