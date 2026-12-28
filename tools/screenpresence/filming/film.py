# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Films the trailer's shots in the game that session.start() has started, and checks every take."""
from __future__ import annotations

import shutil
import time
from collections.abc import Callable, Sequence
from pathlib import Path
from typing import NamedTuple

from . import folders, media, session, take_check, takes, voices
from .cameras import View
from .cues import Cue
from .game_link import GameLink
from .media import Moment
from .places import Place
from .progress import report
from .recorder import Recorder
from .script_lines import declare, move_camera, play_voice, set_form
from .shots import SHOT_BY_NAME, Shot
from .stage import Stage
from .takes import HeardVoice, Take

TRIES = 3                       # a take that isn't good is filmed again, so many times in all
BEFORE_CAMERA_MOVES_S = 0.7     # the recording has begun
AFTER_CAMERA_STOPS_S = 0.3
STILL_S = 0.5                   # how long is recorded for a single picture, and which one is taken
STILL_AT_S = 0.3
FIRST_PICTURE_S = 0.9           # of the sheet that shows a take


class Attempt(NamedTuple):
    """A take, and how it compares with the others of its shot."""

    take: Take
    repeated: float | None          # which share of the pictures comes twice; None: something is wrong with the take
    is_disturbed: bool = False      # somebody else speaks in it


def script_of_line(place: Place, voice: str) -> list[str]:
    """Whoever speaks at a place says a line."""
    return declare("rWho") + [set_form("rWho", place.speaker()), play_voice("rWho", voice)]


def timetable(shot: Shot) -> list[Cue]:
    """Everything that happens in a shot, in the order in which it does."""
    lines = [] if shot.speaks_by_himself else [
        Cue(line.at_s, "a voice", script_of_line(shot.place, line.voice)) for line in shot.lines
    ]
    return sorted([*lines, *shot.cues], key=lambda cue: cue.at_s)


def carry_out(cues: Sequence[Cue], link: GameLink, zero: float, tell: Callable[[Cue], None] | None = None) -> None:
    """Lets things happen at their times, counted from zero (of time.perf_counter)."""
    for cue in cues:
        wait_for(zero + cue.at_s)
        if tell:
            tell(cue)
        link.run(cue.script, cue.what)


def wait_for(moment: float) -> None:
    """Waits until a moment of time.perf_counter."""
    time.sleep(max(0, moment - time.perf_counter()))


class LogReader:
    """What the plugin writes into its log from now on."""

    def __init__(self) -> None:
        self._file = folders.plugin_log()
        self._begin = self._file.stat().st_size if self._file.exists() else 0

    def text(self) -> str:
        """All of it so far."""
        with open(self._file, encoding="utf-8", errors="replace") as file:
            file.seek(self._begin)
            return file.read()


class FilmCrew:
    """Films shots, one after the other."""

    def __init__(self, recorder: Recorder, link: GameLink) -> None:
        self._recorder = recorder
        self._link = link
        self._stage = Stage(link)

    def film(self, names: Sequence[str]) -> None:
        """Films these shots, each until it is good. If one never is, the best of its takes counts."""
        voice_files = voices.fetch(line.voice for name in names for line in SHOT_BY_NAME[name].lines)
        failed = [name for name in names if not self._film_until_good(SHOT_BY_NAME[name], voice_files)]
        report(f"no good take of: {failed} (the best one counts)" if failed else "all takes are good")

    def _film_until_good(self, shot: Shot, voice_files: dict[str, Path]) -> bool:
        """Films a shot, again if its voice is missing or it stutters."""
        attempts = []
        for _ in range(TRIES):
            attempt = self._film_once(shot, voice_files)
            if attempt.take.good:
                return True
            if attempt.repeated is not None:
                attempts.append(attempt)
        if attempts:
            best = min(attempts, key=lambda attempt: attempt.repeated)
            best.take.accepted().write()
        return False

    def _film_once(self, shot: Shot, voice_files: dict[str, Path]) -> Attempt:
        """One take of a shot."""
        self._stage.go_to(shot)
        session.bring_game_to_front()
        log = LogReader()
        last = shot.lines[-1]
        seconds = last.at_s + voices.seconds_of(voices.samples(voice_files[last.voice])) + shot.after_s
        raw = self._record(shot, seconds)
        folder = folders.takes()
        folder.mkdir(parents=True, exist_ok=True)
        file = takes.take_file(folder, shot.name, takes.next_number(folder, shot.name))
        shutil.move(raw, file)
        attempt = _judge(shot, file, seconds, voice_files, log)
        if shot.reload_afterwards:
            session.load_save(self._link)
            self._stage.forget_scene()
        _report_take(attempt)
        return attempt

    def _record(self, shot: Shot, seconds: float) -> Path:
        """Records a shot from the moment the camera sets out until it has arrived; the file."""
        cues = timetable(shot)
        self._recorder.start()
        time.sleep(BEFORE_CAMERA_MOVES_S)
        self._link.run(move_camera(seconds), "move the camera")
        zero = time.perf_counter()
        carry_out(cues, self._link, zero)
        wait_for(zero + seconds + AFTER_CAMERA_STOPS_S)
        return self._recorder.stop()

    def show_ends(self, names: Sequence[str]) -> None:
        """Only two pictures of each shot: from where the camera starts and from where it ends, to set it right."""
        folders.takes().mkdir(parents=True, exist_ok=True)
        for name in names:
            shot = SHOT_BY_NAME[name]
            files = []
            for at_end in (False, True):
                self._stage.go_to(shot, at_end)
                self._recorder.start()
                time.sleep(STILL_S)
                files.append(self._recorder.stop())
            sheet = folders.takes() / f"still_{name}.jpg"
            media.contact_sheet([Moment(file, STILL_AT_S) for file in files], sheet)
            for file in files:
                file.unlink()
            report(name, "->", sheet)


def _judge(shot: Shot, file: Path, seconds: float, voice_files: dict[str, Path], log: LogReader) -> Attempt:
    """Checks a recording, and writes what was found and a few pictures beside it."""
    heard = take_check.hear_voices(file, shot, voice_files)
    new_log = tuple(line.rstrip() for line in log.text().splitlines())
    is_disturbed = shot.is_quiet_place and take_check.hears_somebody_else(voices.samples(file), heard, voices.RATE)
    complete = _is_complete(shot, heard, new_log) and not is_disturbed
    stutter = take_check.measure_stutter(file, shot, heard) if complete else take_check.WORST
    take = Take(
        file=file,
        shot=shot.name,
        good=complete and stutter.is_smooth(),
        repeated=round(stutter.repeated, 4),
        longest_hang=stutter.longest_hang,
        voices=heard,
        cameras=(_rounded(shot.camera.start), _rounded(shot.camera.end)),
        seconds=seconds,
        log=new_log,
    )
    take.write()
    middles = [voice.at_s + voice.seconds * 0.5 for voice in heard][:2]
    media.contact_sheet([Moment(file, second) for second in (FIRST_PICTURE_S, *middles, seconds)], take.sheet)
    return Attempt(take, stutter.repeated if complete else None, is_disturbed)


def _rounded(view: View) -> tuple[float, ...]:
    """A view as it is noted."""
    return tuple(round(float(number), 2) for number in view)


def _is_complete(shot: Shot, heard: Sequence[HeardVoice], log: Sequence[str]) -> bool:
    """Whether everything has happened that should: the voices, and what the plugin has to write into its log."""
    if any(voice.sure <= voices.IS_THERE for voice in heard):
        return False
    expected = shot.expected_log
    return expected is None or sum(line.endswith(expected.line_end) for line in log) >= expected.at_least


def _report_take(attempt: Attempt) -> None:
    """Says how a take is."""
    take = attempt.take
    if take.good:
        verdict = "good"
    elif attempt.is_disturbed:
        verdict = "SOMEBODY ELSE SPEAKS"
    elif attempt.repeated is not None:
        verdict = "STUTTERS"
    else:
        verdict = "NO VOICE, or the log lacks what should be in it"
    found = [(voice.at_s, voice.sure) for voice in take.voices]
    smoothness = f"repeated pictures {take.repeated * 100:.1f} %, longest hang {take.longest_hang}"
    report(take.file.stem, verdict, found, smoothness)
