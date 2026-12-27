# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Puts the trailer together from the newest good take of every shot.

Between two shots the picture tears and turns to static for a moment, as on the robots' screens. After Mr. House's last
word it goes out like an old television, and then comes the title. If local.toml names a teaser, a card announces it and
it follows. It also writes a picture of every shot, for the mod's page.
"""
from __future__ import annotations

import argparse
import os
import re
import subprocess
from collections.abc import Callable, Iterator, Sequence
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from PIL import Image

from ..ffmpeg import run_ffmpeg
from . import HEIGHT, PICTURES_PER_SECOND, WIDTH, folders, media, settings, trailer_pictures, trailer_sound
from .media import Moment
from .shots import SHOT_BY_NAME, SHOTS, Shot
from .takes import choose_takes
from .trailer_pictures import TEASER_CARD, TITLE
from .trailer_plan import DARKNESS, GOING_OUT, LIGHTER_AT_END, TEAR, PlannedShot, plan
from .trailer_sound import RATE, Sound

NAME = "Screen Presence trailer.mp4"
PICTURES = "pictures"                   # their folder beside the trailer
SEED = 38                               # of the static: the same each time
PIECES_AT_ONCE = 3
TEASER_GAIN = 10 ** (6 / 20)            # it may be mastered softer; its loudest moments are rounded
VIDEO = (
    "-c:v", "h264_nvenc", "-preset", "p6", "-tune", "hq", "-rc", "constqp", "-qp", "19", "-bf", "2", "-g", "120",
    "-pix_fmt", "yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
    "-color_range", "tv", "-video_track_timescale", "15360",
)
SOUND = ("-af", "alimiter=limit=0.74:level=false:release=60", "-c:a", "aac", "-b:a", "320k", "-movflags", "+faststart")


# ---------------------------------------------------------------- the pieces of the film

@dataclass(frozen=True)
class RecordedPiece:
    """A piece that is a part of a recording."""

    frames: int
    file: Path
    begin_s: float = 0.0
    filters: str = ""

    def write(self, out: Path) -> None:
        """Encodes it. If the recording is a little short, its last picture stays."""
        filters = f"fps={PICTURES_PER_SECOND},scale={WIDTH}:{HEIGHT},tpad=stop_mode=clone:stop_duration=1"
        filters += f",{self.filters}" if self.filters else ""
        source = ["-ss", f"{self.begin_s:.4f}", "-i", self.file, "-an"]
        run_ffmpeg([*source, "-vf", filters, "-frames:v", str(self.frames), *VIDEO, out])


@dataclass(frozen=True)
class DrawnPiece:
    """A piece whose pictures are drawn, by a function that gives them one after the other."""

    frames: int
    pictures: Callable[[], Iterator[np.ndarray]]

    def write(self, out: Path) -> None:
        """Draws and encodes it."""
        command = ["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{WIDTH}x{HEIGHT}"]
        command += ["-r", str(PICTURES_PER_SECOND), "-i", "-", "-vf", "scale=out_color_matrix=bt709:out_range=tv"]
        encoder = subprocess.Popen([*command, *VIDEO, str(out)], stdin=subprocess.PIPE)
        count = 0
        for picture in self.pictures():
            encoder.stdin.write(picture.tobytes())
            count += 1
        encoder.stdin.close()
        if encoder.wait() != 0 or count != self.frames:
            raise RuntimeError(f"{out}: {count} pictures written, expected {self.frames}")


Piece = RecordedPiece | DrawnPiece


def _last_picture(planned: PlannedShot) -> np.ndarray:
    """A shot's last picture as it is seen in the trailer."""
    cut = planned.shot.cut
    grade = LIGHTER_AT_END if cut.lighter_after_s is not None else cut.grade
    return media.picture(planned.last_picture, grade)


def _shot_pieces(planned: Sequence[PlannedShot], random: np.random.Generator) -> list[Piece]:
    """The shots with the tears between them, then the picture going out, and the title."""
    pieces: list[Piece] = []
    before: np.ndarray | None = None
    for shot in planned:
        if before is not None:
            after = media.picture(shot.first_picture, shot.shot.cut.grade)
            pieces.append(DrawnPiece(TEAR, lambda a=before, b=after: trailer_pictures.tear(random, a, b)))
        pieces.append(RecordedPiece(shot.frames, shot.take.file, shot.picture_begin_s, shot.filters()))
        before = _last_picture(shot)
        what = f"{shot.shot.name:7}{shot.seconds:6.2f} s  from {shot.take.file.name}"
        print(f"{shot.starts_s:6.2f} s  {what}", flush=True)
    return [
        *pieces,
        DrawnPiece(GOING_OUT, lambda: trailer_pictures.go_out(before)),
        DrawnPiece(DARKNESS, trailer_pictures.darkness),
        DrawnPiece(TITLE.frames, lambda: trailer_pictures.show_card(random, TITLE)),
    ]


def _teaser_pieces(teaser: Path, seconds: float, random: np.random.Generator) -> list[Piece]:
    """The card that announces the teaser, and the teaser."""
    return [
        DrawnPiece(DARKNESS, trailer_pictures.darkness),
        DrawnPiece(TEASER_CARD.frames, lambda: trailer_pictures.show_card(random, TEASER_CARD)),
        DrawnPiece(DARKNESS, trailer_pictures.darkness),
        RecordedPiece(round(seconds * PICTURES_PER_SECOND), teaser),
    ]


def _seconds(pieces: Sequence[Piece]) -> float:
    """How long pieces are together."""
    return sum(piece.frames for piece in pieces) / PICTURES_PER_SECOND


# ---------------------------------------------------------------- putting it together

@dataclass(frozen=True)
class Film:
    """All that the trailer consists of."""

    pieces: list[Piece]
    sound: np.ndarray


def _make_sound(planned: Sequence[PlannedShot], seconds: float, wav: Path, random: np.random.Generator) -> np.ndarray:
    """The sound of the trailer, without the teaser: that one has its own music and its own loudness."""
    mixed = trailer_sound.mix(trailer_sound.all_sounds(planned, random), seconds)
    music = folders.music()
    if music:
        mixed = trailer_sound.with_music(mixed, music, [span for shot in planned for span in shot.speech()])
        print("music:", music)
    return trailer_sound.as_loud_as_it_should_be(mixed, wav)


def _make_film(planned: Sequence[PlannedShot], teaser: Path | None, wav: Path) -> Film:
    """Plans every piece and makes the sound."""
    random = np.random.default_rng(SEED)
    pieces = _shot_pieces(planned, random)
    sound = _make_sound(planned, _seconds(pieces), wav, random)
    if teaser:
        samples = media.stereo(teaser, RATE) * TEASER_GAIN
        seconds = len(samples) / RATE
        pieces += _teaser_pieces(teaser, seconds, random)
        begin_s = _seconds(pieces[:-1])
        print(f"{begin_s:6.2f} s  the teaser, {seconds:.1f} s", flush=True)
        sound = trailer_sound.with_teaser(sound, Sound(begin_s, samples), _seconds(pieces))
    return Film(pieces, trailer_sound.with_rounded_peaks(sound))


def _write_film(film: Film, wav: Path, out: Path, keep_pictures: bool) -> None:
    """Encodes the pieces and joins them with the sound. keep_pictures: only the sound of a finished trailer changes."""
    trailer_sound.write_wav(wav, film.sound)
    parts = [out.with_name(f"{out.stem}.{number:02d}.mp4") for number in range(len(film.pieces))]
    part_list = out.with_name(f"{out.stem}.list.txt")
    new = out.with_name(f"{out.stem}.new.mp4")
    if keep_pictures:
        parts = []
        source = ["-i", out]
    else:
        with ThreadPoolExecutor(PIECES_AT_ONCE) as pool:
            list(pool.map(lambda piece, part: piece.write(part), film.pieces, parts))
        part_list.write_text("".join(f"file '{part.name}'\n" for part in parts), encoding="utf-8")
        source = ["-f", "concat", "-safe", "0", "-i", part_list]
    run_ffmpeg([*source, "-i", wav, "-map", "0:v", "-map", "1:a", "-c:v", "copy", *SOUND, new])
    os.replace(new, out)
    for file in (*parts, part_list, wav):
        file.unlink(missing_ok=True)


def _write_pictures(planned: Sequence[PlannedShot], folder: Path) -> None:
    """A picture of every shot, in place of those of the last trailer."""
    folder.mkdir(parents=True, exist_ok=True)
    for file in folder.iterdir():
        if re.fullmatch(r"\d+_\w+\.jpg", file.name):
            file.unlink()
    for number, shot in enumerate(planned, 1):
        voice = shot.take.voices[0]
        moment = Moment(shot.take.file, voice.at_s + voice.seconds * 0.6)
        picture = Image.fromarray(media.picture(moment, shot.shot.cut.grade))
        picture.save(folder / f"{number}_{shot.shot.name}.jpg", quality=93)


def cut(
    takes_folder: Path, out: Path, numbers: dict[str, int], *, teaser: Path | None, only_sound: bool = False,
    shots: Sequence[Shot] = SHOTS,
) -> None:
    """Makes the trailer. numbers: {shot: the number of its take}, for the ones that shall not be the newest."""
    planned = plan(choose_takes(takes_folder, numbers, shots))
    out.parent.mkdir(parents=True, exist_ok=True)
    wav = out.with_name(f"{out.stem}.sound.wav")
    film = _make_film(planned, teaser, wav)
    _write_film(film, wav, out, only_sound)
    _write_pictures(planned, out.parent / PICTURES)
    loudness = trailer_sound.loudness(out)
    size_mb = out.stat().st_size / 1e6
    print(
        f"{out}: {_seconds(film.pieces):.1f} s, {size_mb:.0f} MB, {loudness.lufs} LUFS, peak {loudness.peak_db} dB"
    )


def _take_number(word: str) -> tuple[str, int]:
    """Reads "vic=2"."""
    shot, _, number = word.partition("=")
    if shot not in SHOT_BY_NAME or not number.isdigit():
        raise argparse.ArgumentTypeError(f"{word}: say <shot>=<number of the take>, for example vic=2")
    return shot, int(number)


def main(arguments: Sequence[str]) -> None:
    """The command "cut"."""
    parser = argparse.ArgumentParser(prog="python tools/sp.py film cut", description=__doc__.split("\n")[0])
    parser.add_argument("takes", nargs="*", type=_take_number, metavar="shot=number", help="this take, not the newest")
    parser.add_argument("--sound", action="store_true", help="only the sound anew, the pictures of the last one stay")
    parser.add_argument("--from", dest="folder", type=Path, help="the folder of the takes (usual: the workspace's)")
    parser.add_argument("--out", type=Path, help="the file (usual: in the workspace)")
    parser.add_argument("--no-teaser", action="store_true", help="without the video that local.toml names")
    options = parser.parse_args(arguments)
    cut(
        options.folder or folders.takes(), options.out or folders.trailer() / NAME, dict(options.takes),
        teaser=None if options.no_teaser else settings.teaser(), only_sound=options.sound,
    )
