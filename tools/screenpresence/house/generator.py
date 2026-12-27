# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""What the video generator (HeyGen) is asked for each piece, what that costs, and what is still to be made.

Nothing here talks to the generator: the videos are made on its website, with the sound, the picture and the request
that are named here. docs/MAKING-VIDEOS.md tells which settings to use, and why a request has just these words.
"""
from __future__ import annotations

import math
from collections.abc import Iterator, Sequence
from dataclasses import dataclass
from pathlib import Path

from .. import config
from . import folders
from .screens import SCREENS, Portrait, Screen
from .tables import CUT_LIST, PIECE_LIST, read_cut_list, read_table, write_table
from .video import VIDEO_SUFFIXES

CREDITS_PER_MINUTE = 20
ADDED_S = 1.5                   # the generator puts about so much before and after the sound
LONGEST_REQUEST = 1200          # letters
STAY_CALM = (
    "Both arms stay down at his sides and his hands stay below the frame, never visible, for the entire video. "
    "No hand gestures. He expresses himself only with his face, eyebrows, eyes and natural head movement. "
    "When he is silent he looks calmly at the camera with his mouth closed."
)
WORK_FOLDER = "heygen_queue"
REQUEST_FOLDER = "prompts"
UNHEARD_TABLE = "unused_lines.csv"
SHOWN_LETTERS = 90              # of what he says, in the list


def request(portrait: Portrait, direction: str) -> str:
    """The generator's instructions for a video: who it is, what keeps his hands out of it, and how he feels."""
    words = f"{portrait.description} {STAY_CALM} {direction}"
    if len(words) > LONGEST_REQUEST:
        raise SystemExit(f"a request may have {LONGEST_REQUEST} letters, this one has {len(words)}: {direction}")
    return words


def write_request(folder: Path, piece: str, words: str) -> None:
    """Keeps a request beside its piece."""
    (folder / REQUEST_FOLDER).mkdir(parents=True, exist_ok=True)
    with open(folder / REQUEST_FOLDER / f"{piece}.txt", "w", encoding="utf-8") as file:
        file.write(words + "\n")


def cost(seconds: float) -> float:
    """The credits that a video of such a piece takes; the generator rounds up."""
    return (seconds + ADDED_S) * CREDITS_PER_MINUTE / 60


def unheard_files() -> set[str]:
    """The voice files that the game never plays, from the table that unheard.py writes."""
    path = folders.videos() / UNHEARD_TABLE
    if not path.exists():
        raise SystemExit(f"{path} is missing: python tools/sp.py house unheard")
    return {row["voice_file"] for row in read_table(path)}


@dataclass
class Order:
    """A video that is still to be made."""

    screen: Screen
    piece: str
    priority: int               # 1 is what players meet first
    credits: int
    seconds: float
    lines: int
    audio: Path
    direction: str
    text: str
    month: int = 0              # in which month the credits are enough for it

    @property
    def request(self) -> str:
        """What the generator is asked."""
        return request(self.screen.portrait, self.direction)


def _made(screen: Screen) -> set[str]:
    """The pieces that have a video."""
    folder = folders.videos() / screen.generated
    if not folder.is_dir():
        return set()
    return {path.stem for path in folder.iterdir() if path.suffix.lower() in VIDEO_SUFFIXES}


def _directions(screen: Screen) -> dict[str, dict[str, str]]:
    """How he feels in each of the automatic pieces, by the first part of their names."""
    return {row["piece"]: row for row in read_table(folders.TABLES / screen.directions, delimiter="|")}


def _order(screen: Screen, folder: Path, row: dict[str, str], priority: int, direction: str) -> Order:
    """The order for a row of a list of pieces."""
    audio = folder / row["audio_file"]
    if not audio.exists():
        raise SystemExit(f"{audio} is missing")
    seconds = float(row["duration_s"])
    return Order(
        screen=screen,
        piece=row["chunk"],
        priority=priority,
        credits=math.ceil(cost(seconds)),
        seconds=round(seconds, 1),
        lines=int(row["lines"]),
        audio=audio,
        direction=direction,
        text=row["text"],
    )


def _grouped_orders(screen: Screen) -> Iterator[Order]:
    """The pieces put together by hand that have no video yet."""
    folder = folders.videos() / screen.grouped
    if not screen.grouped or not (folder / PIECE_LIST).exists():
        return
    made = _made(screen)
    for row in read_table(folder / PIECE_LIST):
        if row["chunk"] not in made:
            yield _order(screen, folder, row, 1, row["direction"])


def _packed_orders(screen: Screen, settled: set[str]) -> Iterator[Order]:
    """The automatic pieces that have no video yet, unless all their lines are settled."""
    folder = folders.videos() / screen.packed
    if not (folder / PIECE_LIST).exists():
        return
    made = _made(screen)
    directions = _directions(screen)
    files: dict[str, list[str]] = {}
    for cut in read_cut_list(folder / CUT_LIST):
        files.setdefault(cut.piece, []).append(cut.voice_file)
    for row in read_table(folder / PIECE_LIST):
        piece = row["chunk"]
        if piece in made or settled.issuperset(files[piece]):
            continue
        direction = directions.get(piece.split("_")[0])
        if direction is None:
            raise SystemExit(f"data/house/{screen.directions} doesn't say how he feels in {piece}")
        yield _order(screen, folder, row, int(direction["priority"]), direction["direction"])


def orders() -> list[Order]:
    """Every video that is still to be made, in the order in which they are worth making."""
    settled = unheard_files()
    for screen in SCREENS.values():
        cut_list = folders.videos() / screen.grouped / CUT_LIST
        if screen.grouped and cut_list.exists():
            settled |= {cut.voice_file for cut in read_cut_list(cut_list)}
    found = [
        order for screen in SCREENS.values() for order in (*_grouped_orders(screen), *_packed_orders(screen, settled))
    ]
    places = {name: place for place, name in enumerate(SCREENS)}
    found.sort(key=lambda order: (not order.screen.comes_first, order.priority, places[order.screen.name]))
    return found


def plan_months(found: Sequence[Order], credits_a_month: int, credits_left: int) -> int:
    """Says for each order in which month there are credits for it. Returns the number of months."""
    month, left = 1, credits_left
    for order in found:
        if order.credits > left:
            month, left = month + 1, credits_a_month
        left -= order.credits
        order.month = month
    return month


def _write_table(found: Sequence[Order], path: Path) -> None:
    """The orders as a table, with their whole requests."""

    def below_workspace(file: Path) -> str:
        """A path as the table shows it."""
        return file.relative_to(config.workspace()).as_posix()

    columns = ["month", "who", "piece", "priority", "credits", "seconds", "lines"]
    columns += ["audio", "picture", "tint", "direction", "prompt", "text"]
    rows = [
        {
            "month": order.month,
            "who": order.screen.title,
            "piece": order.piece,
            "priority": order.priority,
            "credits": order.credits,
            "seconds": order.seconds,
            "lines": order.lines,
            "audio": below_workspace(order.audio),
            "picture": below_workspace(folders.inputs() / order.screen.portrait.picture),
            "tint": below_workspace(folders.inputs() / order.screen.tint),
            "direction": order.direction,
            "prompt": order.request,
            "text": order.text,
        }
        for order in found
    ]
    write_table(path, rows, columns)


def _totals(name: str, found: Sequence[Order], mark: str = "") -> str:
    """A row of the overview."""
    minutes = sum(order.seconds for order in found) / 60
    lines = sum(order.lines for order in found)
    credits = sum(order.credits for order in found)
    cells = [name, f"{len(found)}", f"{lines}", f"{minutes:.0f}", f"{credits:,}"]
    return "| " + " | ".join(mark + cell + mark for cell in cells) + " |\n"


def _write_overview(found: Sequence[Order], path: Path, months: int, credits_a_month: int, credits_left: int) -> None:
    """The orders as a page to read, month by month."""
    with open(path, "w", encoding="utf-8") as file:
        file.write(
            "# What is left to make with HeyGen\n\n"
            "Nothing here has been uploaded or generated. Avatar 6 Turbo, 16:9, 1080p, default motion, "
            f"{CREDITS_PER_MINUTE} credits a minute.\n"
            f"The months assume {credits_left} credits in the first one and {credits_a_month} in each after it.\n\n"
            "| Who | Pieces | Lines | Minutes | Credits |\n|---|---|---|---|---|\n"
        )
        for screen in SCREENS.values():
            file.write(_totals(screen.title, [order for order in found if order.screen is screen]))
        file.write(_totals("All", found, "**"))
        for month in range(1, months + 1):
            now = [order for order in found if order.month == month]
            file.write(f"\n## Month {month}: {len(now)} pieces, {sum(order.credits for order in now)} credits\n\n")
            file.write("| Piece | Who | Credits | How he feels | Begins with |\n|---|---|---|---|---|\n")
            for order in now:
                text = order.text[:SHOWN_LETTERS].replace("|", "/")
                file.write(
                    f"| {order.piece} | {order.screen.title} | {order.credits} | {order.direction} | {text}... |\n"
                )


def run(credits_a_month: int, credits_left: int | None) -> None:
    """The step "to-make": writes the table, the overview and the requests of everything that is still to be made."""
    left = credits_a_month if credits_left is None else credits_left
    found = orders()
    months = plan_months(found, credits_a_month, left)
    folder = folders.videos() / WORK_FOLDER
    folder.mkdir(parents=True, exist_ok=True)
    for order in found:
        write_request(folder, order.piece, order.request)
    _write_table(found, folder / "queue.csv")
    _write_overview(found, folder / "queue.md", months, credits_a_month, left)
    print(f"{len(found)} pieces, {sum(order.credits for order in found):,} credits, {months} months: {folder}")
