# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The copies for the download: the big screen's clips made smaller, the others as they are, all without sound.

The clips in the workspace stay the masters. The copies have no sound because the plugin only reads the pictures, and
the sound of the clips is the game's own recordings, which aren't ours to give away.

Every small copy is compared with its clip before it counts: the same number of pictures, and how alike they are. The
results are kept in checked.json, which screenpresence.packaging reads. So the step can be stopped and goes on where it
was; a clip that has changed since is made again. It pauses while the game runs.
"""
from __future__ import annotations

import json
import re
import shutil
import subprocess
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path

from . import folders
from .clip_names import IDLE
from .video import x264

VIDEO = x264("slow", 24, "-aq-mode", "3")
CLIP_FOLDERS = ("clips", "dam/clips", "dam/screens")    # the same below the masters and below the copies
SMALLER_FOLDER = "clips"
AS_IT_IS = (IDLE,)          # it plays all the time, and is already light to decode
LEFT_OUT = ("check.png",)
RECORD = "checked.json"
LEAST_LIKENESS = 0.945      # SSIM of a whole clip: 0.956 to 0.974 in the 24 clips that were measured
LEAST_PICTURE = 0.90        # ... and of its worst picture: 0.931
GAME = "FalloutNV.exe"
GAME_CHECK_S = 20
JOBS = 4
THREADS = "3"               # for each of them
REPORT_EVERY = 25

_IN_BACKGROUND = subprocess.IDLE_PRIORITY_CLASS | subprocess.CREATE_NO_WINDOW


def _run(*command: str | Path) -> str:
    """Runs a program with the lowest priority and returns what it writes."""
    done = subprocess.run([str(part) for part in command], capture_output=True, text=True, creationflags=_IN_BACKGROUND)
    if done.returncode:
        raise RuntimeError(f"{command[-1]}: {done.stderr[-300:]}")
    return done.stdout


def _game_runs() -> bool:
    """Whether the game is running: it needs the computer for itself."""
    return GAME in _run("tasklist", "/FI", f"IMAGENAME eq {GAME}")


def _count_pictures(video: Path) -> int:
    """How many pictures a video has."""
    options = ["-select_streams", "v:0", "-count_packets", "-show_entries", "stream=nb_read_packets", "-of", "csv=p=0"]
    return int(_run("ffprobe", "-v", "error", *options, video).strip().strip(","))


def has_sound(video: Path) -> bool:
    """Whether a video has a sound track."""
    options = ["-select_streams", "a", "-show_entries", "stream=index", "-of", "csv=p=0"]
    return bool(_run("ffprobe", "-v", "error", *options, video).strip())


def remove_sound(video: Path) -> bool:
    """Takes the sound out of a video, its pictures stay as they are. Returns whether there was any."""
    if not has_sound(video):
        return False
    part = _unfinished(video)
    options = ["-map", "0:v:0", "-c", "copy", "-an", "-movflags", "+faststart"]
    _run("ffmpeg", "-v", "error", "-y", "-i", video, *options, part)
    if _count_pictures(part) != _count_pictures(video) or has_sound(part):
        raise RuntimeError(f"{video}: taking out the sound went wrong")
    part.replace(video)
    return True


def _unfinished(video: Path) -> Path:
    """The name that a file has while it is being written."""
    return video.with_name(video.name + ".part.mp4")


@dataclass
class Copy:
    """What checked.json knows about a small copy. The names of the fields are those in the file."""

    of: list[int]               # size and time of the clip it was made from
    bytes: int
    pictures: int
    alike: float
    worst: float
    problems: list[str]


def _state(clip: Path) -> list[int]:
    """What tells whether a clip has changed."""
    status = clip.stat()
    return [status.st_size, int(status.st_mtime)]


class CopyMaker:
    """Makes the small copies and keeps the record."""

    def __init__(self, masters: Path, copies: Path) -> None:
        self._masters = masters
        self._copies = copies
        self._record_path = copies / RECORD
        self._lock = threading.Lock()
        self.stop = threading.Event()
        self.record: dict[str, Copy] = {}
        if self._record_path.exists():
            found = json.loads(self._record_path.read_text(encoding="utf-8"))
            self.record = {name: Copy(**entry) for name, entry in found.items()}

    def copy_as_it_is(self) -> None:
        """Copies what isn't made smaller, among it the lists that the plugin reads."""
        for name in CLIP_FOLDERS:
            target = self._copies / name
            target.mkdir(parents=True, exist_ok=True)
            for path in (self._masters / name).iterdir():
                is_made_smaller = name == SMALLER_FOLDER and path.suffix == ".mp4" and path.name not in AS_IT_IS
                if path.is_file() and not is_made_smaller and path.name not in (*LEFT_OUT, RECORD):
                    shutil.copy2(path, target / path.name)

    def names(self) -> list[str]:
        """The clips that are made smaller."""
        return sorted(
            path.name for path in (self._masters / SMALLER_FOLDER).glob("*.mp4") if path.name not in AS_IT_IS
        )

    def forget_others(self, names: list[str]) -> None:
        """Takes clips that are gone out of the record."""
        for name in set(self.record) - set(names):
            del self.record[name]

    def write_record(self) -> None:
        """Writes checked.json, in one go so that it is never half written."""
        new = self._record_path.with_name(RECORD + ".new")
        entries = {name: vars(entry) for name, entry in self.record.items()}
        new.write_text(json.dumps(entries, indent=0), encoding="utf-8")
        new.replace(self._record_path)

    def _is_done(self, name: str, clip: Path, copy: Path) -> bool:
        """Whether the small copy is there and was made from the clip as it is now."""
        entry = self.record.get(name)
        if not entry or entry.of != _state(clip) or not copy.exists():
            return False
        return copy.stat().st_size == entry.bytes

    def make(self, name: str) -> None:
        """Makes and checks one small copy, unless it is there already."""
        clip = self._masters / SMALLER_FOLDER / name
        copy = self._copies / SMALLER_FOLDER / name
        if self._is_done(name, clip, copy):
            return
        while _game_runs() and not self.stop.is_set():
            time.sleep(GAME_CHECK_S)
        if self.stop.is_set():
            return
        state, part = _state(clip), _unfinished(copy)
        options = ["-map", "0:v:0", *VIDEO, "-threads", THREADS, "-an", "-movflags", "+faststart"]
        _run("ffmpeg", "-v", "error", "-y", "-threads", THREADS, "-i", clip, *options, part)
        entry = self._check(clip, part, state)
        part.replace(copy)
        with self._lock:
            self.record[name] = entry
            self.write_record()
            if len(self.record) % REPORT_EVERY == 0 or entry.problems:
                print(time.strftime("%H:%M"), len(self.record), name, *entry.problems, flush=True)

    @staticmethod
    def _check(clip: Path, copy: Path, state: list[int]) -> Copy:
        """Compares a small copy with its clip, picture by picture."""
        compare = ["-lavfi", "[0:v][1:v]ssim=stats_file=-", "-an", "-f", "null", "-"]
        report = _run("ffmpeg", "-v", "error", "-threads", THREADS, "-i", copy, "-i", clip, *compare)
        likeness = [float(value) for value in re.findall(r"Y:([\d.]+)", report)]
        average, worst = sum(likeness) / len(likeness), min(likeness)
        wanted, pictures = _count_pictures(clip), _count_pictures(copy)
        problems = []
        if wanted != pictures or len(likeness) != wanted:
            problems.append(f"{pictures} pictures instead of {wanted}, {len(likeness)} compared")
        if average < LEAST_LIKENESS or worst < LEAST_PICTURE:
            problems.append(f"looks different: {average:.3f}, worst {worst:.3f}")
        return Copy(state, copy.stat().st_size, pictures, round(average, 4), round(worst, 4), problems)

    def finish(self, names: list[str]) -> None:
        """When all are there: makes sure that no video has sound."""
        videos = list(self._copies.rglob("*.mp4"))
        with ThreadPoolExecutor(JOBS) as pool:
            silenced = sum(pool.map(remove_sound, videos))
        for name in names:
            self.record[name].bytes = (self._copies / SMALLER_FOLDER / name).stat().st_size
        self.write_record()
        print(f"{len(videos)} videos in all, the sound taken out of {silenced}")


def run(most: int | None = None, masters: Path | None = None, copies: Path | None = None) -> None:
    """The step "small-copies"; most: only the first so many clips."""
    maker = CopyMaker(masters or folders.videos(), copies or folders.small_copies())
    maker.copy_as_it_is()
    names = maker.names()
    maker.forget_others(names)
    failed = 0
    with ThreadPoolExecutor(JOBS) as pool:
        jobs = {name: pool.submit(maker.make, name) for name in names[:most]}
        try:
            for name, job in jobs.items():
                error = job.exception()
                if error:
                    failed += 1
                    print(f"FAILED {name}: {error}", flush=True)
        except KeyboardInterrupt:
            maker.stop.set()
            raise
    record = maker.record
    if len(record) == len(names):
        maker.finish(names)
    before, after = sum(entry.of[0] for entry in record.values()), sum(entry.bytes for entry in record.values())
    share = after / max(before, 1)
    print(f"{len(record)} of {len(names)} clips, {before / 1e9:.2f} -> {after / 1e9:.2f} GB ({share:.1%})")
    problems = {name: entry.problems for name, entry in record.items() if entry.problems}
    print(f"problems: {problems or 'none'}; failed: {failed or 'none'}")
    if record:
        name, entry = min(record.items(), key=lambda item: (item[1].alike, item[1].worst))
        print(f"least alike: {name}, {entry.alike}, worst picture {entry.worst}")
