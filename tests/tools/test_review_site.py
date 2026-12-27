# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The folder of a page, and the small web server that shows it and saves the notes."""
from __future__ import annotations

import http.client
import json
import re
import threading
import unittest
from typing import Any

from review_lines import ReviewFolders, made_up_pair, review_line
from screenpresence.review import takes
from screenpresence.review.occasions import DRAWN_FACES
from screenpresence.review.page_data import parse_lines
from screenpresence.review.server import ReviewServer
from screenpresence.review.site import PAGE_FILES, Site

JANE = DRAWN_FACES["jane"].page
JSON_HEADER = {"Content-Type": "application/json"}


class PageFolder(ReviewFolders):
    """site.py."""

    def make(self, films: dict[int, bytes], **changes: Any) -> Site:
        """Writes the page with these lines and their films, two in a file."""
        site = Site(JANE)
        for number, content in films.items():
            film = self.write(self.folder / "films" / f"{number}.mp4", content)
            site.add(review_line(number, tab="greet", **changes), film, f"lines{(number - 1) // 2}")
        site.write()
        return site

    def film_of(self, number: int) -> bytes:
        """The bytes that a line's entry in lines.json names."""
        folder = self.sites / "jane"
        line = next(line for line in self.read_lines() if line.number == number)
        file, first, end = re.fullmatch(r"(.+)#(\d+)-(\d+)", line.video).groups()
        return (folder / file).read_bytes()[int(first):int(end)]

    def read_lines(self) -> list:
        """What lines.json says."""
        return parse_lines((self.sites / "jane" / "lines.json").read_text(encoding="utf-8"))

    def test_every_line_finds_its_film(self) -> None:
        """In a file that it shares with others."""
        self.make({1: b"first", 2: b"second one", 3: b"third"})
        self.assertEqual([self.film_of(number) for number in (1, 2, 3)], [b"first", b"second one", b"third"])
        self.assertEqual(len(list((self.sites / "jane" / "media").iterdir())), 2)

    def test_lines_are_sorted_by_their_numbers(self) -> None:
        """In whatever order they were added; each keeps its film."""
        self.make({3: b"third", 1: b"first", 2: b"second"})
        self.assertEqual([line.number for line in self.read_lines()], [1, 2, 3])
        self.assertEqual([self.film_of(number) for number in (1, 2, 3)], [b"first", b"second", b"third"])

    def test_only_what_has_changed_gets_another_name(self) -> None:
        """What is no longer used goes."""
        media = self.sites / "jane" / "media"
        self.make({1: b"first", 2: b"second one", 3: b"third"})
        before = {path.name for path in media.iterdir()}
        self.make({1: b"first", 2: b"second one", 3: b"better"})
        after = {path.name for path in media.iterdir()}
        self.assertEqual(len(before & after), 1)
        self.assertEqual(len(after), 2)
        self.assertEqual(self.film_of(3), b"better")

    def test_the_page_is_complete(self) -> None:
        """Every script and style that is named is there, and nothing comes from elsewhere."""
        self.make({1: b"first"})
        folder = self.sites / "jane"
        page = (folder / "index.html").read_text(encoding="utf-8")
        self.assertIn("<h1>Jane</h1>", page)
        self.assertIn(JANE.accent.dark, page)
        for name in re.findall(r'(?:href|src)="([^"]+)"', page):
            self.assertTrue((folder / name).is_file(), name)
        for script in (folder / "js").iterdir():
            for name in re.findall(r'from "\./([^"]+)"', script.read_text(encoding="utf-8")):
                self.assertTrue((folder / "js" / name).is_file(), name)
        for path in PAGE_FILES.rglob("*.*"):
            self.assertNotRegex(path.read_text(encoding="utf-8"), r"https?://(?!www\.w3\.org)", path.name)

    def test_elements_that_the_scripts_ask_for(self) -> None:
        """A name that is only in one of the two would be a mistake."""
        ids = set(re.findall(r'id="([\w-]+)"', (PAGE_FILES / "index.html").read_text(encoding="utf-8")))
        for script in (PAGE_FILES / "js").iterdir():
            asked = set(re.findall(r'\$\("([\w-]+)"\)', script.read_text(encoding="utf-8")))
            self.assertLessEqual(asked, ids, script.name)

    def test_answers_and_news(self) -> None:
        """They come from the workspace."""
        takes.remember_judged("jane", [review_line(1), review_line(2, take="another")])
        self.write(self.memory / "jane" / "answers.json", b'{"1_1": "Slower now."}')
        self.make({1: b"first", 2: b"second"})
        first, second = self.read_lines()
        self.assertEqual((first.answer, first.news), ("Slower now.", ""))
        self.assertEqual((second.answer, second.news), ("", "new"))

    def test_nothing_is_lost_in_the_file(self) -> None:
        """Also a wait that starts with the film, and two versions."""
        line = review_line(1, waits_from_s=0.0, cue="", pair=made_up_pair("second"))
        site = Site(JANE)
        site.add(line, self.write(self.folder / "film.mp4", b"film"), "lines0")
        site.write()
        read = self.read_lines()[0]
        self.assertEqual((read.waits_from_s, read.cue, read.pair.current), (0.0, "", "second"))
        self.assertEqual(read.note_id, "1_1@take1-mark")


class Server(ReviewFolders):
    """server.py, on a port that is free."""

    def setUp(self) -> None:
        super().setUp()
        self.write(self.sites / "jane" / "index.html", b"<h1>Jane</h1>")
        self.write(self.sites / "jane" / "js" / "main.js", b"start();")
        self.server = ReviewServer(0, self.sites)
        self.port = self.server.server_address[1]
        thread = threading.Thread(target=self.server.serve_forever)
        thread.start()
        self.addCleanup(self.server.server_close)
        self.addCleanup(thread.join)
        self.addCleanup(self.server.shutdown)

    def ask(self, method: str, path: str, body: object = None, **headers: str) -> tuple[int, str, str]:
        """Sends a request; the status, the type and the content of the answer."""
        connection = http.client.HTTPConnection("127.0.0.1", self.port, timeout=10)
        self.addCleanup(connection.close)
        names = {name.replace("_", "-"): value for name, value in headers.items()}
        content = None if body is None else json.dumps(body)
        connection.request(method, path, content, JSON_HEADER | names if body is not None else names)
        response = connection.getresponse()
        return response.status, response.headers.get_content_type(), response.read().decode()

    def notes(self) -> dict:
        """What is saved in the workspace."""
        return json.loads((self.memory / "jane" / "notes.json").read_text(encoding="utf-8"))

    def test_files_and_their_types(self) -> None:
        """A browser runs no script of the wrong type."""
        self.assertEqual(self.ask("GET", "/jane/"), (200, "text/html", "<h1>Jane</h1>"))
        self.assertEqual(self.ask("GET", "/jane/js/main.js"), (200, "text/javascript", "start();"))
        self.assertIn("/jane/", self.ask("GET", "/")[2])
        self.assertEqual(self.ask("GET", "/jane/js/")[0], 404)
        self.assertEqual(self.ask("GET", "/../workspace/")[0], 404)

    def test_saving_and_removing_a_note(self) -> None:
        """It is in the workspace at once, and the page gets it back."""
        self.assertEqual(json.loads(self.ask("GET", "/jane/notes.json")[2]), {"notes": {}, "rounds": {}})
        note = {"line": "1_1", "choice": "fix", "text": "\u201cHey\u201d is late"}
        self.assertEqual(self.ask("PUT", "/jane/notes/notes/1_1%40take1", note)[0], 200)
        self.assertEqual(self.ask("PUT", "/jane/notes/rounds/all", {"text": "Good."})[0], 200)
        self.assertEqual(self.notes(), {"notes": {"1_1@take1": note}, "rounds": {"all": {"text": "Good."}}})
        self.assertEqual(json.loads(self.ask("GET", "/jane/notes.json")[2]), self.notes())
        self.assertEqual(self.ask("DELETE", "/jane/notes/notes/1_1%40take1")[0], 200)
        self.assertEqual(self.notes()["notes"], {})

    def test_what_is_no_note(self) -> None:
        """Nothing is written for it."""
        for path, body in (
            ("/nobody/notes/notes/1_1", {}), ("/jane/notes/other/1_1", {}), ("/jane/notes/notes/..%2F1", {}),
            ("/jane/notes/notes/1_1", ["a", "list"]), ("/jane/index.html", {}),
        ):
            with self.subTest(path=path):
                self.assertIn(self.ask("PUT", path, body)[0], (400, 404))
        self.assertEqual(self.ask("PUT", "/jane/notes/notes/1_1", {"text": "long " * 50_000})[0], 413)
        self.assertFalse((self.memory / "jane" / "notes.json").exists())

    def test_other_sites_are_refused(self) -> None:
        """A page of another site, or another name for this computer, gets nothing and saves nothing."""
        self.assertEqual(self.ask("GET", "/jane/notes.json", Host="example.org")[0], 403)
        path = "/jane/notes/notes/1_1"
        self.assertEqual(self.ask("PUT", path, {}, Origin="http://example.org")[0], 403)
        self.assertEqual(self.ask("PUT", path, {}, Content_Type="text/plain")[0], 415)
        self.assertEqual(self.ask("PUT", path, {}, Origin=f"http://127.0.0.1:{self.port}")[0], 200)


if __name__ == "__main__":
    unittest.main()
