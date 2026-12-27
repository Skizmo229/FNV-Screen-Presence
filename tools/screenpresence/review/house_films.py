# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The films of Mr. House's lines: the clip that the game shows, the voice that it plays, and his wait after it, once.

The page repeats the wait by itself, from its first picture on. Clips that are already in the game are made smaller
than new ones, so that all of them fit on one page on the web.
"""
from __future__ import annotations

import hashlib
import json
import os
from collections.abc import Sequence
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path
from typing import NamedTuple

from ..ffmpeg import run_ffmpeg
from ..house import folders
from ..house.clip_names import IDLE, rest_clip
from ..house.video import seconds_of_pictures, shown_pictures
from .occasions.house import WHO
from .workspace_files import FILMS

FPS = 25                            # of his clips
AT_ONCE = 4
STAMP_LENGTH = 8
FOR_THE_WEB = ("-movflags", "+faststart")       # so that a film can start before all of it is there
SILENCE = ("-f", "lavfi", "-i", "anullsrc=r=44100:cl=mono")


class Quality(NamedTuple):
    """How a film is made."""

    size: str
    crf: int


NEW_CLIP = Quality("960:600", 25)
CLIP_IN_GAME = Quality("640:400", 31)


@dataclass(frozen=True)
class ClipShelf:
    """The clips of a screen: those the game plays, and those that wait for a verdict."""

    in_game: Path
    waiting: Path
    is_square: bool = False         # the picture gets black sides

    def folder_of(self, clip: str) -> Path | None:
        """Where a clip is. A new one comes before the one in the game."""
        return next((folder for folder in (self.waiting, self.in_game) if (folder / f"{clip}.mp4").exists()), None)

    def fit(self, size: str) -> str:
        """The filter that brings its pictures to this size."""
        if self.is_square:
            return f"scale={size}:force_original_aspect_ratio=decrease:flags=lanczos,pad={size}:(ow-iw)/2:(oh-ih)/2"
        return f"scale={size}:flags=lanczos"


def big_screen() -> ClipShelf:
    """The clips of the big screen in the Lucky 38."""
    return ClipShelf(folders.clips(), folders.videos() / "clips_new")


def dam_robot() -> ClipShelf:
    """The clips of his robot at Hoover Dam."""
    return ClipShelf(folders.dam_clips(), folders.videos() / "dam" / "clips_new", is_square=True)


def power_plant() -> ClipShelf:
    """The clips of the control panels in Hoover Dam's power plant."""
    return ClipShelf(folders.dam_screens(), folders.videos() / "dam" / "screens_new", is_square=True)


class ClipFilm(NamedTuple):
    """The film of a line."""

    path: Path
    seconds: float
    waits_from_s: float | None
    in_game: bool


class _Sources(NamedTuple):
    """What a film is made of."""

    clips: tuple[Path, ...]         # the line, and his wait if he waits
    in_game: bool

    @property
    def quality(self) -> Quality:
        """Only what is new has to be looked at closely."""
        return CLIP_IN_GAME if self.in_game else NEW_CLIP


def _sources(shelf: ClipShelf, clip: str) -> _Sources:
    """The files of a line. There may be a new wait alone, for a line that is in the game."""
    folder = shelf.folder_of(clip)
    if folder is None:
        raise FileNotFoundError(f"there is no clip {clip}")
    rest = rest_clip(shelf.waiting, clip)
    in_game = folder == shelf.in_game and not rest.exists()
    if not rest.exists():
        rest = rest_clip(folder, clip)
    clips = folder / f"{clip}.mp4", rest
    return _Sources(clips if rest.exists() else clips[:1], in_game)


def _stamp(sources: Sequence[Path], settings: object) -> str:
    """Changes with the files that a film is made of, and with how it is made."""
    files = [(path.name, path.stat().st_size, int(path.stat().st_mtime)) for path in sources]
    return hashlib.md5(json.dumps([settings, files]).encode()).hexdigest()[:STAMP_LENGTH]


def _finished(name: str, stamp: str) -> tuple[Path, bool]:
    """Where a film belongs, and whether it is there already."""
    path = FILMS / WHO / f"{name}.{stamp}.mp4"
    return path, path.exists()


def _write(path: Path, arguments: Sequence[str | Path]) -> None:
    """Makes a film, and removes the one before."""
    path.parent.mkdir(parents=True, exist_ok=True)
    unfinished = path.with_suffix(".unfinished.mp4")
    run_ffmpeg([*arguments, "-pix_fmt", "yuv420p", "-c:a", "aac", "-ac", "1", *FOR_THE_WEB, unfinished])
    for old in path.parent.glob(f"{path.name.split('.')[0]}.*.mp4"):
        if old != unfinished:
            old.unlink()
    os.replace(unfinished, path)


def film_line(shelf: ClipShelf, clip: str) -> ClipFilm:
    """The film of a line; it is only made if there is none, or if a clip has changed."""
    sources = _sources(shelf, clip)
    waits_from_s = shown_pictures(sources.clips[0]) / FPS if len(sources.clips) > 1 else None
    quality = sources.quality
    path, is_there = _finished(clip, _stamp(sources.clips, [*quality, waits_from_s]))
    if not is_there:
        count = len(sources.clips)
        joined = "".join(f"[{index}:v]fps={FPS}[v{index}];" for index in range(count))
        joined += "".join(f"[v{index}]" for index in range(count))
        joined += f"concat=n={count}:v=1,{shelf.fit(quality.size)}[v];[{count}:a]apad[a]"
        inputs = [part for source in sources.clips for part in ("-i", source)]
        voice = folders.videos() / "audio" / f"{clip}.wav"
        # The page jumps to the start of the wait: a picture that is complete by itself makes that quick
        key_picture = ["-force_key_frames", f"{waits_from_s:.3f}"] if waits_from_s else []
        _write(path, [
            *inputs, "-i", voice, "-filter_complex", joined, "-map", "[v]", "-map", "[a]", "-shortest",
            "-c:v", "libx264", "-threads", "3", "-preset", "medium", "-crf", str(quality.crf), "-g", "25", *key_picture,
            "-b:a", "80k",
        ])
    return ClipFilm(path, round(seconds_of_pictures(path), 2), waits_from_s, sources.in_game)


def film_idle(shelf: ClipShelf, name: str) -> ClipFilm:
    """The film of the loop for when nobody talks to him. All of it is a wait, and there is no voice."""
    folder = next(folder for folder in (shelf.waiting, shelf.in_game) if (folder / IDLE).exists())
    source = folder / IDLE
    mark = hashlib.md5(source.read_bytes()).hexdigest()[:STAMP_LENGTH]
    path, is_there = _finished(name, mark)
    if not is_there:
        _write(path, [
            "-i", source, *SILENCE, "-vf", shelf.fit(NEW_CLIP.size), "-shortest",
            "-c:v", "libx264", "-preset", "medium", "-crf", str(NEW_CLIP.crf), "-g", "25", "-b:a", "32k",
        ])
    return ClipFilm(path, round(seconds_of_pictures(path), 2), 0.0, folder == shelf.in_game)


def film_lines(jobs: Sequence[tuple[ClipShelf, str]]) -> dict[str, ClipFilm]:
    """The films of these lines, by the names of their clips."""
    with ThreadPoolExecutor(AT_ONCE) as pool:
        films = pool.map(lambda job: film_line(*job), jobs)
        return {clip: film for (_, clip), film in zip(jobs, films)}


def on_the_shelf(clip: str) -> bool:
    """Whether this line was ever filmed."""
    return any((FILMS / WHO).glob(f"{clip}.*.mp4"))
