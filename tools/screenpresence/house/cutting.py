# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Cuts generated videos into one clip for every line, with his rests after them.

A video is called like its piece, with anything behind the name: g05_021-026.mp4, or 042_00120EFC.mp4 for a speech that
was made again by itself. It is lined up with the sound of its piece, coloured, and cut where the piece's cut list says.
The black sides are cropped off; what is left has the shape of the screen. The clips are masters in full quality:
small_copies.py makes the ones for the download.

Videos are taken from the oldest to the newest, so when a line is in more than one, the newest counts. Every line is
checked for hands (hands.py). Where they can be hidden behind his still body, they are; where they can't, the line is
refused.
"""
from __future__ import annotations

from collections.abc import Sequence
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
from pathlib import Path

from . import folders, hands, script
from .alignment import GOOD_MATCH, align
from .clip_names import ORDER_FILE, rest_clip
from .eyes import write_late
from .morphing import JOIN_S, join_length, require_program
from .rests import SETTLE_S, SHORTEST_S, RestMaker, WayIntoIdle, read_ways_into_idle
from .screens import HOUSE, Screen
from .stretches import StillBody, Stretch
from .tables import NEXT_LINE, PIECE_AUDIO, CutLine, read_cut_list
from .video import VIDEO_SUFFIXES, VideoInfo, probe, tint_filter
from .waits import WaitMaker

ANTICIPATE_S = 0.16         # his face starts to move so long before the next speech (measured)
ASPECT_ROOM = 0.01          # a video that is narrower than the screen by more than this has been cropped
LENGTH_ROOM_S = 0.05
SOUND = ("-map", "0:a", "-c:a", "aac", "-b:a", "128k")
NO_SOUND = ("-an",)
IDLE_PREFIX = "idle"        # videos in which he only waits; idle.py makes the idle from them
JOBS = 4
HAND_JOBS = 2


@dataclass(frozen=True)
class Options:
    """What the command line can change."""

    height: int = 0                 # of the clips; 0 = what the screen asks for
    with_sound: bool = True         # for looking at them; the plugin only shows the pictures
    rests_only: bool = False
    ignore_hands: bool = False      # somebody looked at the video and there are none
    jobs: int = JOBS


@dataclass
class Piece:
    """A piece as far as cutting is concerned: its lines and its sound."""

    name: str
    sound: Path
    lines: list[CutLine] = field(default_factory=list)


@dataclass
class Plan:
    """Which pictures of which video make each clip, by the names of the lines."""

    clips: dict[str, Stretch] = field(default_factory=dict)
    rests: dict[str, Stretch] = field(default_factory=dict)
    into_idle: set[str] = field(default_factory=set)        # lines after which he goes straight into the idle
    problems: int = 0

    def complain(self, message: str) -> None:
        """Says that something is wrong, and counts it."""
        print(message)
        self.problems += 1


class Timeline:
    """Turns seconds in the sound of a piece into numbers of pictures in its video."""

    def __init__(self, info: VideoInfo, offset_s: float) -> None:
        self.fps = info.fps
        self.count = int(info.seconds * info.fps)
        self._offset_s = offset_s

    def picture(self, seconds: float) -> int:
        """The picture at this time, or the nearest one that there is."""
        return min(self.count, max(0, round((seconds + self._offset_s) * self.fps)))


def screen_filters(screen: Screen, height: int = 0) -> str:
    """The filters that make the screen's picture from a generated one: colour, without the black sides, and size."""
    filters = [tint_filter(folders.inputs() / screen.tint), f"crop=trunc(ih*{screen.portrait.aspect}/2)*2:ih"]
    if height:
        filters.append(f"scale=-2:{height}:flags=lanczos")
    return ",".join(filters)


def read_pieces(cut_lists: Sequence[Path]) -> dict[str, Piece]:
    """All pieces in these cut lists, by name."""
    pieces: dict[str, Piece] = {}
    for path in cut_lists:
        for line in read_cut_list(path):
            sound = path.parent / PIECE_AUDIO / f"{line.piece}.wav"
            pieces.setdefault(line.piece, Piece(line.piece, sound)).lines.append(line)
    return pieces


def _piece_of(video: Path, pieces: dict[str, Piece]) -> Piece | None:
    """The piece after which a video is named."""
    return next((piece for name, piece in pieces.items() if video.name.startswith(name)), None)


def find_videos(place: Path, pieces: dict[str, Piece]) -> list[Path]:
    """The video, or those in a folder, from the oldest to the newest; only the newest one of each piece."""
    found = [place]
    if place.is_dir():
        found = [path for path in place.iterdir() if path.suffix.lower() in VIDEO_SUFFIXES]
    found = [path for path in found if not path.name.lower().startswith(IDLE_PREFIX)]
    newest: dict[str, Path] = {}
    for video in sorted(found, key=lambda path: path.stat().st_mtime):
        piece = _piece_of(video, pieces)
        newest[piece.name if piece else str(video)] = video
    return sorted(newest.values(), key=lambda path: path.stat().st_mtime)


class Planner:
    """Works out the plan, video by video."""

    def __init__(self, screen: Screen, still: StillBody, found_hands: dict[Path, hands.Found], lively: bool) -> None:
        self.plan = Plan()
        self._screen = screen
        self._still = still
        self._found_hands = found_hands
        self._lively = lively       # rests get blinks, and a silence that is too short for one is left to the idle
        self._ways = read_ways_into_idle() if lively else {}

    def add(self, video: Path, piece: Piece | None) -> None:
        """Plans the clips of a video; a line that an earlier one has too is taken from this one."""
        if piece is None:
            self.plan.complain(f"skip {video.name}: its name doesn't begin with that of a piece")
            return
        info = probe(video)
        if info.width / info.height < self._screen.portrait.aspect - ASPECT_ROOM:
            size = f"{info.width}x{info.height}"
            self.plan.complain(f"skip {video.name}: {size} is narrower than the screen; the generator cropped it")
            return
        aligned = align(video, piece.sound)
        if aligned.match < GOOD_MATCH:
            self.plan.complain(
                f"skip {video.name}: its sound is not that of {piece.name} (match {aligned.match:.2f}); "
                "is it named after the right piece?"
            )
            return
        missing_s = aligned.offset_s + piece.lines[-1].clip_end_s - info.seconds
        if missing_s > LENGTH_ROOM_S:
            self.plan.complain(f"{video.name} ends {missing_s:.2f} s before its sound: the last clip will be short")
        timeline = Timeline(info, aligned.offset_s)
        for line in piece.lines:
            self._add_line(video, timeline, line, line is piece.lines[-1])
        cut = sum(line.clip_name in self.plan.clips for line in piece.lines)
        offset_ms = aligned.offset_s * 1000
        print(
            f"{video.name}: {cut} of {len(piece.lines)} lines, "
            f"the sound starts {offset_ms:+.0f} ms into the video (match {aligned.match:.2f})"
        )

    def _add_line(self, video: Path, timeline: Timeline, line: CutLine, is_last: bool) -> None:
        """Plans one line's clip and what comes after it."""
        name, fps = line.clip_name, timeline.fps
        first, end = timeline.picture(line.start_s), timeline.picture(line.clip_end_s)
        found = self._found_hands.get(video)
        state = hands.judge(found, first, end, fps) if found else hands.CLEAN
        if state == hands.REFUSED:
            self.plan.complain(
                f"REFUSED {name} ({video.name} {first / fps:.1f}-{end / fps:.1f} s): a hand reaches his head or neck. "
                "Look at the video: if there is none, cut it again with --ignore-hands, else generate it again"
            )
            return
        if state == hands.HIDDEN:
            print(f"{name}: hands in the picture, hidden behind his still body")
        whole = Stretch(video, 0, timeline.count, fps, self._still if state == hands.HIDDEN else None)
        self.plan.rests.pop(name, None)
        self.plan.into_idle.discard(name)
        if line.after != NEXT_LINE:
            end = self._add_rest(whole, timeline, line, is_last)
        self.plan.clips[name] = whole.part(first, end - first)

    def _add_rest(self, whole: Stretch, timeline: Timeline, line: CutLine, is_last: bool) -> int:
        """Plans what he does after the last line of a speech. Returns the picture before which the line's clip ends."""
        name, fps = line.clip_name, timeline.fps
        # He must not get ready for the next speech. The last one has none, so all there is can be used.
        next_line = timeline.picture(line.clip_end_s)
        end = timeline.count if is_last else next_line - round(ANTICIPATE_S * fps)
        first = timeline.picture(line.voice_end_s + SETTLE_S)
        is_long = end - first >= SHORTEST_S * fps
        way = self._ways.get(name)
        if way is None and self._lively and line.after == script.PLAYER_CHOICE and not is_long:
            way = WayIntoIdle()
        if way is not None:
            self.plan.into_idle.add(name)
            return self._leaving_picture(timeline, line, way, timeline.count if is_last else next_line)
        if is_long and self._screen.has_waits:
            self.plan.rests[name] = whole.part(first, end - first)
            return end - join_length(end - first, fps)      # the loop goes on from here
        return end

    @staticmethod
    def _leaving_picture(timeline: Timeline, line: CutLine, way: WayIntoIdle, last: int) -> int:
        """The picture at which he leaves for the idle. After it there are some more of his own, if there is room."""
        room = round(JOIN_S * timeline.fps)
        if way.stop_s is not None:
            last = min(last, timeline.picture(line.voice_end_s + way.stop_s))
            room = 1
        return min(timeline.picture(line.voice_end_s + way.leave_s), last - room)


def _find_hands(videos: Sequence[Path], screen: Screen, ignore: bool) -> dict[Path, hands.Found]:
    """Looks for hands in all videos; empty if nobody wants to know, or if it can't be told for this portrait."""
    still = hands.still_body(screen.portrait)
    if ignore:
        return {}
    if not still.exists():
        print(
            f"NOT CHECKED FOR HANDS: {still.head_zone} and {still.body} haven't been made yet. Look at the videos "
            "yourself, then make them from good ones: python tools/sp.py house hands --learn <video>..."
        )
        return {}
    with ThreadPoolExecutor(HAND_JOBS) as pool:
        return dict(zip(videos, pool.map(lambda video: hands.find(video, still), videos)))


def _write_clips(plan: Plan, target: Path, filters: str, rest_maker: RestMaker, options: Options) -> int:
    """Encodes everything in the plan. Returns the number of rests that became loops."""
    for name in plan.clips:
        if name not in plan.rests:
            rest_clip(target, name).unlink(missing_ok=True)     # one from an earlier video doesn't fit
    sound = list(SOUND if options.with_sound else NO_SOUND)
    clips = {} if options.rests_only else plan.clips
    with ThreadPoolExecutor(options.jobs) as pool:
        written = [
            pool.submit(clip.encode, target / f"{name}.mp4", filters, sound) for name, clip in clips.items()
        ]
        looped = [
            pool.submit(rest_maker.make, rest, name, rest_clip(target, name)) for name, rest in plan.rests.items()
        ]
        for clip in written:
            clip.result()
        return sum(rest.result() for rest in looped)


def run(place: Path, target: Path, screen: Screen, options: Options) -> bool:
    """The step "cut": cuts a video, or all in a folder. Returns whether everything went well."""
    require_program()
    pieces = read_pieces(screen.cut_lists())
    videos = find_videos(place, pieces)
    target.mkdir(parents=True, exist_ok=True)
    height = options.height or screen.clip_height
    filters = screen_filters(screen, height)
    # His blinks were taken from the big screen's picture, in its full size
    lively = screen.portrait is HOUSE and not height and folders.blink_library().exists()
    found_hands = _find_hands(videos, screen, options.ignore_hands)
    planner = Planner(screen, hands.still_body(screen.portrait), found_hands, lively)
    for video in videos:
        planner.add(video, _piece_of(video, pieces))
    plan = planner.plan
    for name in sorted(plan.into_idle):
        print(f"{name}: goes over into the idle")
    wait_maker = WaitMaker(folders.inputs() / screen.tint) if lively and plan.rests else None
    loops = _write_clips(plan, target, filters, RestMaker(filters, wait_maker), options)
    if options.rests_only:
        print(f"{loops} rests in {target}")
        return True
    script.write_order(script.read_script(screen.voice), target / ORDER_FILE)
    write_late(target, screen.portrait.eyes)
    print(f"{len(plan.clips)} clips and {loops} rests in {target}")
    return not plan.problems
