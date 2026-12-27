# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""When Mr. House says each word: the page marks the word that is heard, and a note names it.

A small speech recognition model listens to his recordings, on the processor. What it hears is compared with the script:
words that are the same get the time at which they were heard, those between them are spread evenly. The mod itself
doesn't need this, so a line that nobody has listened to yet simply has all its words spread evenly.
"""
from __future__ import annotations

import difflib
from collections.abc import Mapping, Sequence
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from typing import NamedTuple

from ..house import folders
from ..house.script import ScriptLine, read_script
from ..json_files import read_json, write_json
from ..lips.packages import need
from .occasions.house import WHO
from .workspace_files import WORD_TIMES, memory

MODEL = "base"
BEAM_SIZE = 5
LISTENERS, THREADS = 4, 2
PROMPT = "Mr. House, the Platinum Chip, Securitrons, the Lucky 38, the NCR."
SURE_ENOUGH = 0.75          # if less of the script was heard than this, somebody should look at it


class HeardStart(NamedTuple):
    """When a word was heard."""

    seconds: float
    word: str


class Job(NamedTuple):
    """A recording to listen to."""

    clip: str
    recording: Path
    text: str
    seconds: float


class Heard(NamedTuple):
    """What came out of it."""

    clip: str
    starts: list[float]         # of each word of the script
    share: float                # how much of the script was heard


def _bare(word: str) -> str:
    """A word as words are compared."""
    return "".join(letter for letter in word.lower() if letter.isalnum())


def word_starts(text: str, heard: Sequence[HeardStart], seconds: float) -> list[float]:
    """When each word of a text starts: as heard where they agree, spread evenly in between."""
    words = text.split()
    matcher = difflib.SequenceMatcher(
        None, [_bare(word) for word in words], [_bare(start.word) for start in heard], autojunk=False
    )
    known = {}
    for in_text, in_heard, length in matcher.get_matching_blocks():
        for index in range(length):
            known[in_text + index] = heard[in_heard + index].seconds
    places = [(-1, 0.0), *sorted(known.items()), (len(words), seconds)]
    for (before, from_s), (behind, to_s) in zip(places, places[1:]):
        for index in range(before + 1, behind):
            known[index] = from_s + (to_s - from_s) * (index - before) / (behind - before)
    starts = []
    latest = 0.0
    for index in range(len(words)):
        latest = max(latest, known[index])
        starts.append(round(latest, 2))
    return starts


def read_word_times(scripts: Mapping[str, ScriptLine]) -> dict[str, list[float]]:
    """{name of a clip: when each word of its script starts}."""
    known = read_json(memory(WHO) / WORD_TIMES)
    missing = [clip for clip in scripts if clip not in known]
    if missing:
        print(f"{len(missing)} lines have no word times yet: python tools/sp.py review words")
    return {
        clip: known.get(clip) or word_starts(line.house_line, (), line.duration_s) for clip, line in scripts.items()
    }


def _listen(jobs: Sequence[Job]) -> list[Heard]:
    """Listens to some recordings. It runs in a process of its own, with a model of its own."""
    model = need("faster_whisper").WhisperModel(MODEL, device="cpu", compute_type="int8", cpu_threads=THREADS)
    found = []
    for job in jobs:
        segments, _ = model.transcribe(
            str(job.recording), language="en", word_timestamps=True, beam_size=BEAM_SIZE, initial_prompt=PROMPT,
            condition_on_previous_text=False,
        )
        heard = [HeardStart(word.start, word.word) for segment in segments for word in segment.words]
        said = {_bare(start.word) for start in heard}
        words = job.text.split()
        share = sum(_bare(word) in said for word in words) / max(1, len(words))
        found.append(Heard(job.clip, word_starts(job.text, heard, job.seconds), share))
    return found


def run(only: Sequence[str] = ()) -> None:
    """The step "words": listens to every line of his that has no word times yet, or to those with these clip names."""
    path = memory(WHO) / WORD_TIMES
    known = read_json(path)
    recordings = folders.videos() / "audio"
    jobs = [
        Job(line.clip_name, recordings / f"{line.clip_name}.wav", line.house_line, line.duration_s)
        for voice in ("house", "dam")
        for line in read_script(voice)
        if (line.clip_name in only if only else line.clip_name not in known) and line.house_line
    ]
    jobs = [job for job in jobs if job.recording.exists()]
    if not jobs:
        print("every line has its word times")
        return
    need("faster_whisper")          # so that it is missed here and not in every process
    with ProcessPoolExecutor(min(LISTENERS, len(jobs))) as pool:
        for found in pool.map(_listen, [jobs[first::LISTENERS] for first in range(min(LISTENERS, len(jobs)))]):
            for heard in found:
                known[heard.clip] = heard.starts
                if heard.share < SURE_ENOUGH:
                    print(f"{heard.clip}: only {heard.share:.0%} of the script was heard")
    write_json(path, dict(sorted(known.items())))
    print(f"{path}: {len(jobs)} new lines, {len(known)} in all")
