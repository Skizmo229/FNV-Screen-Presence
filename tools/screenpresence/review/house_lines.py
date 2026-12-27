# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Makes the page of Mr. House: every line that has a clip, on the big screen and at Hoover Dam, and his long waits.

A line's number is its place among all lines of its screen, whether they have a clip or not, so it never changes. The
big screen comes first, then its long wait, then his robot at Hoover Dam and its long wait, then the power plant.
"""
from __future__ import annotations

import dataclasses
import math
import re
from collections.abc import Mapping, Sequence
from dataclasses import dataclass, field

from ..house import folders, generator
from ..house.screens import SCREENS, Screen
from ..house.script import ScriptLine, read_script
from ..house.tables import CUT_LIST, PIECE_LIST, CutLine, read_cut_list, read_table
from ..json_files import read_json
from ..packaging import NotReady
from . import house_takes, house_words
from .face_review import STAGE_DIRECTIONS, YOU_SAY
from .house_films import ClipFilm, ClipShelf, big_screen, dam_robot, film_idle, film_lines, on_the_shelf, power_plant
from .occasions.house import DAM_TAB, HOUSE_PAGE, PANELS_TAB, WAITING_TAB, WHO, tab_of
from .page_data import LaneMark, Remake, ReviewLine, WordStart
from .site import Site
from .workspace_files import APPROVED, WAITS, memory

BIG_SCREEN, DAM_ROBOT, POWER_PLANT = SCREENS["lucky38"], SCREENS["hoover_dam"], SCREENS["power_plant"]
IDLE_LINE, DAM_IDLE_LINE = "idle", "idle_dam"
IDLE_CREDITS, DAM_IDLE_CREDITS = 10, 3
IDLE_CUE = "After 6 seconds of waiting, and whenever nobody talks to him"
DAM_IDLE_CUE = "Before he speaks and after his last line"
SAYS_NOTHING = "(says nothing)"

WAITS_FOR_YOU = "waits for you"     # in the strip under the film
SHORTEST_WAIT_S = 1.6               # of silence at the end of a film that is worth a mark there
NO_DIRECTION = "No mood asked for"  # the first videos were made before there were directions
DIRECTIONS_WITHOUT_TABLE = {"g43": "He is displeased but composed, always in control, with a steady gaze."}

NOT_SPOKEN = re.compile(r"\[[A-Z]+\]")                                  # "[FAILED]" in the script
# The writers' notes are in capitals, and are written small but for these
NAMES_IN_NOTES = re.compile(r"\b(benny|tops|fort|chip|caesar|strip|house|ncr)\b")


# ---------------------------------------------------------------- which lines there are

@dataclass(frozen=True)
class HouseLine:
    """A line that has a clip."""

    number: int
    cut: CutLine                    # from the list that gives it its number
    script: ScriptLine
    shelf: ClipShelf
    video: house_takes.SourceVideo
    remake: Remake
    tab: str

    @property
    def id(self) -> str:
        """Its name on the page: the form id without zeros in front, and the number of the response."""
        return page_id(self.cut)


def page_id(cut: CutLine) -> str:
    """The name of a line on the page."""
    return cut.line_id.lower().lstrip("0")


def _count_speeches(cuts: Sequence[CutLine]) -> dict[str, int]:
    """{dialogue record: the number of its speech}, counted as in data/house."""
    records = dict.fromkeys(cut.record for cut in cuts)
    return {record: number for number, record in enumerate(records, 1)}


def remakes_of(cuts: Sequence[CutLine]) -> dict[str, Remake]:
    """{dialogue record: what it takes to make its speech again}. cuts: from recordings of whole speeches."""
    speeches: dict[str, list[CutLine]] = {}
    for cut in cuts:
        speeches.setdefault(cut.record, []).append(cut)
    return {
        record: Remake(record, len(speech), math.ceil(generator.cost(speech[-1].clip_end_s - speech[0].start_s)))
        for record, speech in speeches.items()
    }


@dataclass
class _Collector:
    """Goes through the screens and gives every line its number."""

    videos: Mapping[str, house_takes.SourceVideo]
    lines: list[HouseLine] = field(default_factory=list)
    next_number: int = 1

    def next_place(self) -> int:
        """Hands out a number."""
        self.next_number += 1
        return self.next_number - 1

    def add(self, screen: Screen, folder: str, shelf: ClipShelf, tab: str, remakes: Mapping[str, Remake]) -> None:
        """Adds the lines of a screen that have a clip. folder: that of the cut list which counts them."""
        script = {line.clip_name: line for line in read_script(screen.voice)}
        cuts = read_cut_list(folders.videos() / folder / CUT_LIST)
        speeches = _count_speeches(cuts)
        for cut in cuts:
            number = self.next_place()
            if shelf.folder_of(cut.clip_name) is None:
                continue
            video = self.videos.get(cut.clip_name)
            if video is None:
                raise NotReady(f"{cut.clip_name} has a clip, but its video isn't in the folder {screen.generated}")
            line_tab = tab or tab_of(page_id(cut), video.short_piece, speeches[cut.record], cut.piece.split("_")[0])
            line = HouseLine(number, cut, script[cut.clip_name], shelf, video, remakes[cut.record], line_tab)
            self.lines.append(line)


@dataclass(frozen=True)
class HouseLines:
    """Everything that is on the page."""

    lines: list[HouseLine]
    idle_number: int
    dam_idle_number: int


def read_house_lines() -> HouseLines:
    """All lines that have a clip, in the order of their numbers."""
    speeches = remakes_of(read_cut_list(folders.videos() / BIG_SCREEN.recordings / CUT_LIST))
    dam_speeches = remakes_of(read_cut_list(folders.videos() / DAM_ROBOT.recordings / CUT_LIST))
    panels = read_table(folders.videos() / POWER_PLANT.grouped / PIECE_LIST)
    panel_lines = read_cut_list(folders.videos() / POWER_PLANT.grouped / CUT_LIST)
    one_piece = Remake(PANELS_TAB, len(panel_lines), sum(int(piece["credits"]) for piece in panels))

    collector = _Collector(house_takes.source_videos(BIG_SCREEN))
    collector.add(BIG_SCREEN, BIG_SCREEN.packed, big_screen(), "", speeches)
    idle_number = collector.next_place()
    collector.add(DAM_ROBOT, DAM_ROBOT.packed, dam_robot(), DAM_TAB, dam_speeches)
    dam_idle_number = collector.next_place()
    panel_remakes = dict.fromkeys((cut.record for cut in panel_lines), one_piece)
    collector.add(POWER_PLANT, POWER_PLANT.grouped, power_plant(), PANELS_TAB, panel_remakes)
    return HouseLines(collector.lines, idle_number, dam_idle_number)


# ---------------------------------------------------------------- what the page says about them

def cue_of(script: ScriptLine) -> str:
    """What the line answers, and the writers' own remark on it."""
    asked = STAGE_DIRECTIONS.sub("", script.player_prompt).strip()
    cue = YOU_SAY + asked if asked and asked != script.topic else "He speaks first"
    notes = [note.strip() for note in script.directions.split("|") if note.strip()]
    remark = "; ".join(note.lower() if note.isupper() else note for note in notes)
    remark = NAMES_IN_NOTES.sub(lambda name: name[0].upper() if name[0] == "ncr" else name[0].capitalize(), remark)
    return f"{cue} (script note: {remark})" if remark else cue


def _directions() -> dict[str, str]:
    """How he was meant to feel in each piece, by the first part of its name."""
    directions = dict(DIRECTIONS_WITHOUT_TABLE)
    for table in (BIG_SCREEN.directions, BIG_SCREEN.grouping, DAM_ROBOT.grouping):
        for row in read_table(folders.TABLES / table, delimiter="|"):
            directions[row["piece"]] = row["direction"]
    for row in read_table(folders.videos() / POWER_PLANT.grouped / PIECE_LIST):
        directions[row["chunk"].split("_")[0]] = row["direction"]
    return directions


def _direction_of(video: house_takes.SourceVideo, directions: Mapping[str, str]) -> str:
    """How he was meant to feel in a video. A speech that was made again by itself has a request of its own."""
    request = folders.videos() / BIG_SCREEN.recordings / generator.REQUEST_FOLDER / f"{video.piece}.txt"
    if request.exists():
        return request.read_text(encoding="utf-8").rpartition(generator.STAY_CALM)[2].strip()
    return directions.get(video.short_piece, NO_DIRECTION)


def _describe(line: HouseLine, direction: str, starts: Sequence[float], wait_number: int | None) -> ReviewLine:
    """What the page says about a line, but for its film."""
    text = " ".join(NOT_SPOKEN.sub(" ", line.script.house_line).split())
    words = text.split()
    take = house_takes.take_name(line.video.mark, wait_number)
    return ReviewLine(
        id=line.id,
        number=line.number,
        tab=line.tab,
        cue=cue_of(line.script),
        text=text,
        take=take,
        version=take,               # a clip looks different when it is made smaller; that is no news
        seconds=0.0,
        voice_ends_s=line.script.duration_s,
        words=tuple(WordStart(start, word) for start, word in zip(starts[-len(words):], words)),
        lane=(LaneMark(0.0, direction),),
        remake=line.remake,
    )


def describe(lines: Sequence[HouseLine]) -> list[ReviewLine]:
    """What the page says about these lines, but for their films."""
    directions = _directions()
    waits = read_json(memory(WHO) / WAITS)
    starts = house_words.read_word_times({line.cut.clip_name: line.script for line in lines})
    return [
        _describe(line, _direction_of(line.video, directions), starts[line.cut.clip_name], waits.get(line.id))
        for line in lines
    ]


def with_film(line: ReviewLine, film: ClipFilm) -> ReviewLine:
    """A line with what only its film tells."""
    voice_ends_s = round(min(line.voice_ends_s, film.seconds), 2)
    lane = line.lane
    if film.seconds - line.voice_ends_s > SHORTEST_WAIT_S:
        lane += (LaneMark(voice_ends_s, WAITS_FOR_YOU),)
    return dataclasses.replace(
        line, seconds=film.seconds, voice_ends_s=voice_ends_s, lane=lane, waits_from_s=film.waits_from_s,
        in_game=film.in_game,
    )


def _add_idle(site: Site, shelf: ClipShelf, line_id: str, number: int, tab: str, cue: str, credits: int) -> None:
    """Adds the loop for when nobody talks to him, as a line of its own."""
    film = film_idle(shelf, line_id)
    take = film.path.name.split(".")[1]
    line = ReviewLine(
        id=line_id,
        number=number,
        tab=tab,
        cue=cue,
        text=SAYS_NOTHING,
        take=take,
        version=take,
        seconds=film.seconds,
        voice_ends_s=0.0,
        words=tuple(WordStart(0.0, word) for word in SAYS_NOTHING.split()),
        lane=(LaneMark(0.0, WAITS_FOR_YOU),),
        waits_from_s=0.0,
        in_game=film.in_game,
        remake=Remake(line_id, 1, credits),
    )
    site.add(line, film.path, line_id)


def _check_approved(lines: Sequence[ReviewLine]) -> None:
    """Says which lines were judged right with another take: their clips have changed since."""
    approved = read_json(memory(WHO) / APPROVED)
    changed = [line.id for line in lines if approved.get(line.id, line.take) != line.take]
    if changed:
        print(f"approved, but with another video or wait now: {', '.join(changed)}")


def make_site(only: Sequence[str] = ()) -> Site:
    """Makes the films that are missing, and puts the page together.

    only: these lines, or the lines of these pieces (h12). Of the others, those are on the page that were filmed before.
    """
    found = read_house_lines()
    names = {name for line in found.lines for name in (line.id, line.video.short_piece)}
    unknown = set(only) - names
    if unknown:
        raise NotReady(f"there is no line or piece {', '.join(sorted(unknown))}")

    def is_shown(line: HouseLine) -> bool:
        """Whether the line is wanted, or there is a film of it anyway."""
        return not only or line.id in only or line.video.short_piece in only or on_the_shelf(line.cut.clip_name)

    lines = [line for line in found.lines if is_shown(line)]
    films = film_lines([(line.shelf, line.cut.clip_name) for line in lines])
    site = Site(HOUSE_PAGE)
    for line, about in zip(lines, describe(lines)):
        film = films[line.cut.clip_name]
        site.add(with_film(about, film), film.path, line.video.short_piece)
    _add_idle(site, big_screen(), IDLE_LINE, found.idle_number, WAITING_TAB, IDLE_CUE, IDLE_CREDITS)
    _add_idle(site, dam_robot(), DAM_IDLE_LINE, found.dam_idle_number, DAM_TAB, DAM_IDLE_CUE, DAM_IDLE_CREDITS)
    _check_approved(site.lines)
    return site
