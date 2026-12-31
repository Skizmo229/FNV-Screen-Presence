# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Makes the page of a drawn face: reads its lines, films them, and puts together what the page says about them."""
from __future__ import annotations

import dataclasses
import difflib
from collections.abc import Mapping, Sequence
from pathlib import Path

from .. import config
from ..faces.acting.approval import fingerprint
from ..faces.acting.directions import marks_of
from ..faces.acting.lines import Line, dialogue_of, read_lines
from ..faces.acting.script import Script, read_script
from ..faces.acting.word_times import word_times
from ..faces.export.lines import pack_lines
from ..packaging import NotReady
from . import pairs, takes
from .face_file_lines import FaceFile
from .face_review import YOU_SAY, FaceReview, Occasion
from .films import LEAD_S, Film, FilmShelf, Shot
from .mood_grid import mood_picture
from .page_data import LaneMark, ReviewLine, WordStart
from .site import Site
from .workspace_files import FILMS

SAME_WORDS = 0.97           # so alike two texts must be to count as the same: the script has typing errors
FILMS_IN_A_FILE = 16        # a page on the web may have only so many files
PAIR_ENDING = "-pair"

Versions = Mapping[str, pairs.Versions]


# ---------------------------------------------------------------- what the page says about a line

def _occasions(review: FaceReview, lines: Sequence[Line], script: Script) -> list[tuple[Line, Occasion]]:
    """The lines in the order of the page, tab by tab, and there as the game's data has them; when each is said."""
    forms = {line.id: line.source.first_form | int(line.id.split("_")[0], 16) for line in lines}
    dialogues = {
        source: dialogue_of(source, [forms[line.id] for line in lines if line.source == source])
        for source in {line.source for line in lines}
    }
    tab_places = {tab.id: place for place, tab in enumerate(review.page.tabs)}
    tabs = review.tabs(lines, script)
    found = []
    for line in lines:
        dialogue = dialogues[line.source]
        info = dialogue.infos[forms[line.id]]
        topic = dialogue.topics[info.topic]
        tab, cue = review.occasion_of(dialogue.quests[info.quest], topic)
        if info.prompt and cue.startswith(YOU_SAY):
            cue = YOU_SAY + info.prompt.strip()
        occasion = Occasion(tabs.get(line.id, tab), review.cues.get(line.id, cue))
        place = tab_places[occasion.tab], line.id not in review.first, topic.order, info.order, line.id
        found.append((place, line, occasion))
    return [(line, occasion) for _, line, occasion in sorted(found, key=lambda item: item[0])]


def _text_of(review: FaceReview, line: Line) -> str:
    """What the page shows as the text of a line. The game's script has broken characters where apostrophes were."""
    return " ".join(line.text.replace("\ufffd", "'").split()) or review.noises[line.id]


def spoken_parts(word: str) -> int:
    """How many words the acting makes of one that is written between spaces: two of "lucky-38", none of a dash."""
    parts = word.replace("-", " ").replace("...", " ").split()
    return sum(any(letter.isalnum() for letter in part) for part in parts)


def words_of(text: str, starts: Sequence[float]) -> tuple[WordStart, ...]:
    """Each word of a text with the moment it starts in the film. starts: those of the words that the acting counts."""
    starts = starts or [0.0]
    words = []
    spoken = 0
    for word in text.split():
        words.append(WordStart(round(float(starts[min(spoken, len(starts) - 1)]) + LEAD_S, 2), word))
        spoken += spoken_parts(word)
    return tuple(words)


def _word_starts(line: Line, script: Script) -> list[float]:
    """When each word starts, from its first sound if that is known: that is more exact than what the acting uses."""
    first_sounds: dict[int, float] = {}
    for sound in script.sounds.get(line.id, ()):
        first_sounds.setdefault(sound.word, sound.start)
    return [first_sounds.get(word, start) for word, start in enumerate(word_times(line, script).starts)]


def _describe(review: FaceReview, lines: Sequence[Line], script: Script) -> list[ReviewLine]:
    """What the page says about every line, in its order; the films are still missing."""
    acting = {line.id: fingerprint(line, script) for line in lines}
    known = takes.renewed_takes(takes.read_takes(review.character.name), acting)
    takes.write_takes(review.character.name, known)
    described = [
        ReviewLine(
            id=line.id,
            number=number,
            tab=occasion.tab,
            cue=occasion.cue,
            text=_text_of(review, line),
            take=known[line.id].name,
            version="",
            seconds=0.0,
            voice_ends_s=round(LEAD_S + line.seconds, 2),
            words=words_of(_text_of(review, line), _word_starts(line, script)),
            lane=tuple(LaneMark(round(mark.seconds + LEAD_S, 2), mark.name) for mark in marks_of(line, script)),
        )
        for number, (line, occasion) in enumerate(_occasions(review, lines, script), 1)
    ]
    return link_repeats(described, review.repeats, script) if review.repeats else described


def link_repeats(lines: Sequence[ReviewLine], repeats: str, script: Script) -> list[ReviewLine]:
    """Lets every line in the tab of repeats follow the line that has its words and its moods."""
    letters = {line.id: "".join(letter for letter in line.text.lower() if letter.isalnum()) for line in lines}
    originals = [line for line in lines if line.tab != repeats]

    def original_of(line: ReviewLine) -> ReviewLine | None:
        """The first line that says the same in the same moods."""
        for other in originals:
            if script.directions.get(other.id) != script.directions.get(line.id):
                continue
            if difflib.SequenceMatcher(None, letters[other.id], letters[line.id], False).ratio() >= SAME_WORDS:
                return other
        return None

    linked = []
    for line in lines:
        original = original_of(line) if line.tab == repeats else None
        if original:
            cue = f"{line.cue} (same words as line {original.number}, and follows your verdict there)"
            line = dataclasses.replace(line, same_as=original.id, cue=cue)
        linked.append(line)
    return linked


# ---------------------------------------------------------------- the films

def _face_file(review: FaceReview, lines: Sequence[Line]) -> FaceFile:
    """The face file for the game. It has to fit the acting as it is now, or the takes would be those of other films."""
    path = config.FACE_FILES / review.character.face_file
    if not path.exists() or not path.read_bytes().endswith(pack_lines(review.character)):
        raise NotReady(f"{path} is missing or not up to date: python tools/sp.py faces {review.character.name}")
    return FaceFile(path, [line.name for line in lines])


def _find_versions(review: FaceReview, lines: Sequence[Line], now: FaceFile, older: Path | None) -> Versions:
    """The lines that are shown in two versions. A line on trial isn't compared with an older file as well."""
    found = {}
    if older:
        found.update(pairs.before_and_now(lines, FaceFile(older, [line.name for line in lines]), now))
    folder = FILMS / review.character.name
    folder.mkdir(parents=True, exist_ok=True)
    found.update(pairs.trials(review.character, lines, now, folder))
    return found


def _film(
    review: FaceReview, lines: Sequence[Line], now: FaceFile, versions: Versions, only: Sequence[str]
) -> dict[str, Film]:
    """The films of the lines, by line id, and with PAIR_ENDING those with two versions."""
    shots: dict[str, list[Shot]] = {}
    for line in lines:
        shots[line.id] = [Shot(line.id, line, review.filmed, (now,))]
        if line.id in versions:
            both = versions[line.id].left, versions[line.id].right
            shots[line.id].append(Shot(line.id + PAIR_ENDING, line, review.filmed, both))
    shelf = FilmShelf(review.character.name)
    films = shelf.on_the_shelf([shot for line_shots in shots.values() for shot in line_shots])
    films.update(shelf.film([shot for line_id in only or shots for shot in shots[line_id]]))
    return films


def _with_film(
    review: FaceReview, line: Line, described: ReviewLine, films: Mapping[str, Film], versions: Versions
) -> tuple[ReviewLine, Path] | None:
    """A line of the page and the film that it plays: the one with both versions if there is one. None if there is none.

    The version is always that of the film with the line as it is now.
    """
    film = films.get(line.id)
    if film is None:
        return None
    both = films.get(line.id + PAIR_ENDING) if line.id in versions else None
    if both is None:
        return dataclasses.replace(described, version=film.version, seconds=film.seconds), film.path
    pair = pairs.describe_pair(
        review.character, line, versions[line.id], both.seconds, described.words, review.mouth
    )
    return dataclasses.replace(described, version=film.version, seconds=both.seconds, pair=pair), both.path


def make_site(review: FaceReview, only: Sequence[str] = (), older: Path | None = None) -> Site:
    """Films what has changed, and puts the page of a face together.

    only: films just these lines. The others stay as they were filmed before; those that never were aren't on the page.
    older: an older face file, to be compared with.
    """
    script = read_script(review.character)
    lines = [line for line in read_lines(review.character) if review.only is None or line.id in review.only]
    unknown = set(only) - {line.id for line in lines}
    if unknown:
        raise NotReady(f"{review.character.name} has no line {', '.join(sorted(unknown))}")
    now = _face_file(review, lines)
    versions = _find_versions(review, lines, now, older)
    described = _describe(review, lines, script)
    films = _film(review, lines, now, versions, only)

    site = Site(review.page, mood_picture(review, now.drawings_digest))
    by_id = {line.id: line for line in lines}
    for place, about in enumerate(described):
        ready = _with_film(review, by_id[about.id], about, films, versions)
        if ready:
            first = place - place % FILMS_IN_A_FILE + 1
            site.add(*ready, f"lines{first:03d}")
    if len(site.lines) < len(described):
        print(f"{len(described) - len(site.lines)} lines were never filmed and aren't on the page")
    return site
