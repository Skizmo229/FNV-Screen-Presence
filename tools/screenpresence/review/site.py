# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Writes a page into build/review/<who>: the files of page/ and what they show.

    index.html, css/, js/       the page itself, the same for everybody but for its title and colour
    page.json, lines.json       what it shows (page_data.py)
    moods-<mark>.webp           the small faces of the moods
    media/<name>-<mark>.mp4     the films, several behind each other in one file, because a page on the web may have
                                only so many files; lines.json says which bytes belong to a line

A film or picture with another content has another name. So a page that is open somewhere works on while new files
arrive: first the films, then lines.json, and what is no longer used goes last. The same order is right for a copy of
the page on the web, so what is new and what is gone is printed.
"""
from __future__ import annotations

import dataclasses
import hashlib
import shutil
import string
from pathlib import Path

from ..json_files import read_json, replace_text
from . import takes
from .page_data import CHANGED, NEW, Page, ReviewLine, lines_json, page_json
from .workspace_files import ANSWERS, SITES, memory

PAGE_FILES = Path(__file__).parent / "page"
TEMPLATE = "index.html"
MEDIA = "media"
MARK_LENGTH = 8


def _mark(content: bytes) -> str:
    """A short name for a content."""
    return hashlib.md5(content).hexdigest()[:MARK_LENGTH]


class Site:
    """A page that is being put together."""

    def __init__(self, page: Page, mood_picture: Path | None = None) -> None:
        self.page = page
        self.lines: list[ReviewLine] = []
        self.folder = SITES / page.who
        self._mood_picture = mood_picture
        self._bundles: dict[str, list[tuple[str, Path]]] = {}       # {name: [(line id, film)]}

    def add(self, line: ReviewLine, film: Path, bundle: str) -> None:
        """Adds a line with its film; the films of a bundle share a file. The page has the lines by their numbers."""
        self._bundles.setdefault(bundle, []).append((line.id, film))
        self.lines.append(line)

    def write(self) -> None:
        """Writes everything, and says what is new."""
        self._add_answers_and_news()
        media = self.folder / MEDIA
        media.mkdir(parents=True, exist_ok=True)
        before = {path.name for path in media.iterdir()}
        films = self._write_films(media)
        self._write_page()
        replace_text(self.folder / "lines.json", lines_json(self.lines))
        for name in before - films:
            (media / name).unlink()
        self._report(sorted(films - before), sorted(before - films))

    def _add_answers_and_news(self) -> None:
        """What is said back about a line, and whether it has to be judged again."""
        answers = read_json(memory(self.page.who) / ANSWERS)
        judged = takes.read_judged(self.page.who)
        self.lines = [
            dataclasses.replace(
                line,
                answer=answers.get(line.id, ""),
                news=takes.news_of(line.id, line.take, line.version, judged),
            )
            for line in sorted(self.lines, key=lambda line: line.number)
        ]
        unknown = set(answers) - {line.id for line in self.lines}
        if unknown:
            print(f"{ANSWERS} is also about lines that aren't on the page: {', '.join(sorted(unknown))}")

    def _write_films(self, media: Path) -> set[str]:
        """Writes the files with the films, and tells every line where its own is. Returns their names."""
        names = set()
        videos = {}
        for bundle, films in self._bundles.items():
            content = bytearray()
            places = {}
            for line_id, film in films:
                start = len(content)
                content += film.read_bytes()
                places[line_id] = f"{start}-{len(content)}"
            name = f"{bundle}-{_mark(content)}.mp4"
            names.add(name)
            if not (media / name).exists():
                (media / name).write_bytes(content)
            videos.update({line_id: f"{MEDIA}/{name}#{place}" for line_id, place in places.items()})
        self.lines = [dataclasses.replace(line, video=videos[line.id]) for line in self.lines]
        return names

    def _write_page(self) -> None:
        """The page itself, and what it shows that isn't about a single line."""
        for part in ("css", "js"):
            shutil.rmtree(self.folder / part, ignore_errors=True)
            shutil.copytree(PAGE_FILES / part, self.folder / part)
        colours = {f"accent_{name}": colour for name, colour in self.page.accent._asdict().items()}
        template = string.Template((PAGE_FILES / TEMPLATE).read_text(encoding="utf-8"))
        replace_text(self.folder / TEMPLATE, template.substitute(title=self.page.title, **colours))

        for old in self.folder.glob("moods-*.webp"):
            if self._mood_picture is None or old.name != self._mood_picture.name:
                old.unlink()
        page = self.page
        if self._mood_picture:
            shutil.copyfile(self._mood_picture, self.folder / self._mood_picture.name)
            page = dataclasses.replace(page, mood_picture=self._mood_picture.name)
        replace_text(self.folder / "page.json", page_json(page))

    def _report(self, added: list[str], gone: list[str]) -> None:
        """Says what is on the page and what has changed."""
        size = sum(path.stat().st_size for path in (self.folder / MEDIA).iterdir())
        minutes = sum(line.seconds for line in self.lines) / 60
        print(f"{self.folder}: {len(self.lines)} lines, {minutes:.1f} minutes, {size / 1e6:.0f} MB")
        for tab in self.page.tabs:
            count = sum(line.tab == tab.id for line in self.lines)
            if count:
                print(f"  {tab.title}: {count}")
        for news, says in ((NEW, "to be judged"), (CHANGED, "with other pictures, but acted as before")):
            numbers = [str(line.number) for line in self.lines if line.news == news]
            if numbers:
                print(f"{len(numbers)} {says}: {', '.join(numbers)}")
        print(f"new films: {', '.join(added) or 'none'}")
        if gone:
            print(f"no longer used: {', '.join(gone)}")
