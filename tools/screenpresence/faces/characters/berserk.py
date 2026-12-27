# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The Securitrons gone mad in Old World Blues, with a torn face.

Their fifty recordings are short electronic noises, so there are no words, sounds or moods: the jaw opens as far as the
noise is loud (screenpresence.faces.acting.noises).
"""
from __future__ import annotations

from ..acting.character import Character
from ..acting.vocabulary import EyePose, eye_poses
from .voices import old_world_blues_voice

# Only one eye moves; the other is always squeezed shut. Its lid is drawn half shut or shut and in no other way.
EYES = eye_poses(
    left=(-9, 0),
    right=(9, 1),
    up=(2, -5),
    down=(0, 5),
    lazy_left=(-8, 0),
    changed={
        "wide": EyePose("open", (3, -2)),
        "happy": EyePose("half"),
        "stern": EyePose("half", (5, 0)),
        "sad": EyePose("half", (-5, 0)),
        "wink": EyePose("shut"),
    },
)
EYES = {name: EyePose("half", pose.gaze) if pose.state == "lazy" else pose for name, pose in EYES.items()}

BERSERK = Character(
    name="berserk",
    face_file="ScreenPresence_Berserk.dat",
    eyes=EYES,
    voice=old_world_blues_voice("nvdlc03berserksecuritron"),
    has_words=False,
    workspace_name="broken",
)
