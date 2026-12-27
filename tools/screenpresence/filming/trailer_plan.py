# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Works out how the trailer is cut: nothing is set by hand, the cuts lie at the voices that take_check.py has found."""
from __future__ import annotations

from collections.abc import Sequence
from dataclasses import dataclass
from typing import NamedTuple

from . import PICTURES_PER_SECOND
from .media import Moment
from .shots import Shot
from .takes import Take

# In frames: the picture tears from one shot to the next; it goes out like an old television; darkness.
TEAR = 14
GOING_OUT = 26
DARKNESS = 24

# OBS records the sound so much after the picture. Measured on a flash with a beep (16 to 50 ms), and on Mr. House's
# lips against his clip (17 and 50 ms).
SOUND_DELAY_S = 2 / PICTURES_PER_SECOND
FROM_BLACK = "fade=t=in:st=0.55:d=0.5"      # the first shot: dark while the door opens, then the light blinds


class Span(NamedTuple):
    """From when to when, in seconds."""

    begin_s: float
    end_s: float


@dataclass(frozen=True)
class PlannedShot:
    """A shot in the trailer: which part of its take, and where it goes."""

    shot: Shot
    take: Take
    begin_s: float          # in the sound of the take
    frames: int
    first_frame: int        # in the trailer
    is_first: bool

    @property
    def seconds(self) -> float:
        """How long it is."""
        return self.frames / PICTURES_PER_SECOND

    @property
    def starts_s(self) -> float:
        """When it begins in the trailer."""
        return self.first_frame / PICTURES_PER_SECOND

    @property
    def picture_begin_s(self) -> float:
        """Where its picture begins in the take."""
        return self.begin_s - SOUND_DELAY_S

    @property
    def first_picture(self) -> Moment:
        """Its first picture."""
        return Moment(self.take.file, self.picture_begin_s)

    @property
    def last_picture(self) -> Moment:
        """Its last picture."""
        return Moment(self.take.file, self.picture_begin_s + (self.frames - 1) / PICTURES_PER_SECOND)

    def speech(self) -> list[Span]:
        """When somebody speaks, in the trailer."""
        spans = []
        for voice in self.take.voices:
            begin_s = self.starts_s + voice.at_s - self.begin_s
            spans.append(Span(begin_s, begin_s + voice.seconds))
        return spans

    def filters(self) -> str:
        """The ffmpeg filters that change its picture, "" if there are none."""
        cut = self.shot.cut
        lighter = None
        if cut.lighter_after_s is not None:
            lighter = lighter_from(self.take.voices[-1].at_s + cut.lighter_after_s - self.begin_s)
        return ",".join(part for part in (cut.grade, lighter, FROM_BLACK if self.is_first else None) if part)


def lighter_from(start_s: float) -> str:
    """The filter that makes a picture lighter from a moment on, and less so again when the smoke is lighter itself."""
    more = f"clip((t-{start_s:.3f})/0.35,0,1)"
    less = f"clip((t-{start_s + 0.85:.3f})/0.6,0,1)"
    return f"eq=eval=frame:gamma='1+0.68*{more}-0.46*{less}':contrast='1+0.05*{more}+0.09*{less}'"


LIGHTER_AT_END = "eq=gamma=1.22:contrast=1.14"      # what that filter comes to in the end: for a single picture


def _plan_shot(shot: Shot, take: Take, first_frame: int) -> PlannedShot:
    """Cuts one shot: a little before its first word, and a little after its last."""
    begin_s = max(SOUND_DELAY_S, take.voices[0].at_s - shot.cut.before_s)
    last = take.voices[-1]
    frames = round((last.at_s + last.seconds + shot.cut.after_s - begin_s) * PICTURES_PER_SECOND)
    return PlannedShot(shot, take, begin_s, frames, first_frame, first_frame == 0)


def plan(chosen: Sequence[tuple[Shot, Take]]) -> list[PlannedShot]:
    """Where every shot goes: one after the other, with a tear between two."""
    planned: list[PlannedShot] = []
    frame = 0
    for shot, take in chosen:
        if planned:
            frame += TEAR
        planned.append(_plan_shot(shot, take, frame))
        frame += planned[-1].frames
    return planned
