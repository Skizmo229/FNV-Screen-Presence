# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""A small web server for the pages, only for this computer. It also saves the notes, into the workspace.

    GET     /                               the pages there are
    GET     /<who>/...                      the files of build/review/<who>
    GET     /<who>/notes.json               the notes
    PUT     /<who>/notes/<collection>/<id>  saves one (a JSON object)
    DELETE  /<who>/notes/<collection>/<id>  removes one

Other programs' pages in the same browser could send requests here too. So only requests to this very address are
answered, and notes are only taken as JSON, which a page of another site can't send without asking.
"""
from __future__ import annotations

import html
import http
import json
import re
import urllib.parse
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any

from .notes import NotesFile
from .workspace_files import NOTES, SITES, memory

ADDRESS = "127.0.0.1"
PORT = 8380
LARGEST_NOTE = 100_000      # bytes
JSON_TYPE = "application/json"
NOTES_FILE = re.compile(r"/([a-z0-9_]+)/notes\.json")
NOTE = re.compile(r"/([a-z0-9_]+)/notes/([a-z]+)/([^/]+)")


class ReviewServer(ThreadingHTTPServer):
    """The server, with the pages it shows and the notes it keeps."""

    daemon_threads = True
    request_queue_size = 64     # a browser asks for all scripts of the page at once

    def __init__(self, port: int, sites: Path) -> None:
        self.sites = sites
        self._notes: dict[str, NotesFile] = {}
        super().__init__((ADDRESS, port), _Handler)

    @property
    def hosts(self) -> set[str]:
        """How a browser on this computer addresses it."""
        port = self.server_address[1]
        return {f"{ADDRESS}:{port}", f"localhost:{port}"}

    def pages(self) -> list[str]:
        """The pages that have been made."""
        return sorted(path.parent.name for path in self.sites.glob("*/index.html"))

    def notes_of(self, who: str) -> NotesFile | None:
        """The notes of a page; None if there is no such page."""
        if who not in self.pages():
            return None
        if who not in self._notes:
            self._notes[who] = NotesFile(memory(who) / NOTES)
        return self._notes[who]


class _Handler(SimpleHTTPRequestHandler):
    """Answers one request."""

    server: ReviewServer
    protocol_version = "HTTP/1.1"       # so that a browser can use a connection again
    # Windows may have other types for these in its registry, and a browser runs no script of the wrong type
    extensions_map = {
        ".html": "text/html; charset=utf-8", ".css": "text/css; charset=utf-8", ".js": "text/javascript; charset=utf-8",
        ".json": JSON_TYPE, ".webp": "image/webp", ".mp4": "video/mp4",
    }

    def __init__(self, request: Any, client_address: Any, server: ReviewServer) -> None:
        super().__init__(request, client_address, server, directory=str(server.sites))

    def do_GET(self) -> None:
        """A file, the notes, or the list of pages."""
        if not self._is_from_here():
            return
        path = urllib.parse.urlsplit(self.path).path
        notes = NOTES_FILE.fullmatch(path)
        if notes:
            self._send_notes(notes[1])
        elif path == "/":
            self._send(self._list_of_pages(), "text/html; charset=utf-8")
        else:
            super().do_GET()

    def do_HEAD(self) -> None:
        """As GET, without the content."""
        if self._is_from_here():
            super().do_HEAD()

    def do_PUT(self) -> None:
        """Saves a note."""
        length = int(self.headers.get("Content-Length") or 0)
        if length > LARGEST_NOTE:
            self._read_past(length)
            self.send_error(http.HTTPStatus.REQUEST_ENTITY_TOO_LARGE)
            return
        content = self.rfile.read(length)
        if not self._is_from_here():
            return
        if self.headers.get_content_type() != JSON_TYPE:
            self.send_error(http.HTTPStatus.UNSUPPORTED_MEDIA_TYPE)
            return
        try:
            entry = json.loads(content)
        except ValueError:
            entry = None
        if isinstance(entry, dict):
            self._put(entry)
        else:
            self.send_error(http.HTTPStatus.BAD_REQUEST, "a note is a JSON object")

    def _read_past(self, length: int) -> None:
        """Throws away what was sent. If a connection is closed before all of it is read, the answer can get lost."""
        while length > 0 and (part := self.rfile.read(min(length, LARGEST_NOTE))):
            length -= len(part)

    def do_DELETE(self) -> None:
        """Removes a note."""
        if self._is_from_here():
            self._put(None)

    def _put(self, entry: dict[str, Any] | None) -> None:
        """Changes a note, and says that it was done."""
        place = NOTE.fullmatch(urllib.parse.urlsplit(self.path).path)
        notes = self.server.notes_of(place[1]) if place else None
        if notes is None:
            self.send_error(http.HTTPStatus.NOT_FOUND)
            return
        try:
            notes.put(place[2], urllib.parse.unquote(place[3]), entry)
        except ValueError as problem:
            self.send_error(http.HTTPStatus.BAD_REQUEST, str(problem))
            return
        self._send("{}", JSON_TYPE)

    def _is_from_here(self) -> bool:
        """Whether a page of this server asks. Says no to all others."""
        origin = self.headers.get("Origin")
        is_own = self.headers.get("Host") in self.server.hosts
        if is_own and (origin is None or urllib.parse.urlsplit(origin).netloc in self.server.hosts):
            return True
        self.send_error(http.HTTPStatus.FORBIDDEN)
        return False

    def _send_notes(self, who: str) -> None:
        """All notes of a page."""
        notes = self.server.notes_of(who)
        if notes is None:
            self.send_error(http.HTTPStatus.NOT_FOUND)
        else:
            self._send(json.dumps(notes.read(), ensure_ascii=False), JSON_TYPE)

    def _list_of_pages(self) -> str:
        """A page with a link to every other one."""
        links = "".join(f'<li><a href="/{who}/">{who}</a></li>' for who in map(html.escape, self.server.pages()))
        return f'<!DOCTYPE html><html lang="en"><meta charset="utf-8"><title>Judging lines</title><ul>{links}</ul>'

    def _send(self, text: str, content_type: str) -> None:
        """Answers with this text."""
        content = text.encode()
        self.send_response(http.HTTPStatus.OK)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(content)))
        self.end_headers()
        self.wfile.write(content)

    def end_headers(self) -> None:
        """Lets the browser ask every time whether a file has changed: the pages are made again and again."""
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()

    def list_directory(self, _path: str) -> None:
        """Folders have no page of their own."""
        self.send_error(http.HTTPStatus.NOT_FOUND)

    def log_message(self, *_: Any) -> None:
        """Only errors are worth a line: see log_error."""

    def log_error(self, message: str, *values: Any) -> None:
        """Says what went wrong."""
        print(f"{self.command} {self.path}: {message % values}", flush=True)


def serve(port: int = PORT) -> None:
    """The step "serve": runs until it is stopped with Ctrl+C."""
    with ReviewServer(port, SITES) as server:
        address = f"http://{ADDRESS}:{server.server_address[1]}/"
        pages = server.pages()
        print("\n".join([f"{address}{who}/" for who in pages] or [f"{address} (no page has been made yet)"]))
        print("Ctrl+C stops it", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
