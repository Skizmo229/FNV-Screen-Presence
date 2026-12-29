# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The documents: every link leads somewhere, and what they name exists.

A name in backticks has to be a file of the repository, or has to stand in some source file: in the one that writes the
file, that reads the setting, or that has the function. So a name that was changed in the code is noticed here.
"""
from __future__ import annotations

import contextlib
import functools
import importlib.util
import io
import re
import unittest
from collections.abc import Iterator
from pathlib import Path

from screenpresence import cli, config
from screenpresence.packaging import settings, settings_file

NOT_IN_GIT = {".git", ".venv", "venv", "build", "dist", "__pycache__", "local.toml", "CLAUDE.local.md"}
WITH_STEPS = ("house", "lips", "film", "review")        # commands whose first argument is a step that --help lists

CODE_BLOCK = re.compile(r"^```.*?^```$", re.DOTALL | re.MULTILINE)
SPAN = re.compile(r"`([^`]+)`")
LINK = re.compile(r"\[[^]]*\]\(([^)\s]+)\)")
HEADING = re.compile(r"^#+ (.+)$", re.MULTILINE)
PLACEHOLDER = re.compile(r"<[^<>]*>|\*")                # <who>, or the * of settings/config.*
FILE = re.compile(r"\S*[/\\]\S*|\S*[\w>]\.(?:\w{1,7}|\*)")
IDENTIFIER = re.compile(r"[A-Za-z_]\w*(?:::\w+)*")
SETTING = re.compile(r"([A-Z]\w+)=\S*")
COMMAND = re.compile(r"tools/sp\.py\s+([a-z]\S*)(?:\s+([a-z][\w-]*))?")
MODULE = re.compile(r"-m (screenpresence[\w.]*)")
OPTION = re.compile(r"(?<![\w-])--[a-z][\w-]*")

# What the documents may name although no source file does: ways to write names, kinds of numbers in FACE-FILES.md,
# commands of others, examples.
OTHER_NAMES = frozenset({
    "PascalCase", "camelCase", "kPascalCase", "snake_case", "CapWords", "UPPER_CASE",
    "i8", "i16", "f32",
    "GetNVSEVersion", "sys.path", "idle_30s.mp4",
    "victor_alert.dds", "jane_alert.dds", "marilyn_alert.dds", "yesman_alert.dds",      # the game's
})


@functools.lru_cache(1)
def repository_files() -> list[Path]:
    """Every file that is in git, or could be."""
    found = []
    for top in config.REPOSITORY.iterdir():
        for path in [top, *top.rglob("*")] if top.is_dir() else [top]:
            if path.is_file() and not NOT_IN_GIT & set(path.relative_to(config.REPOSITORY).parts):
                found.append(path)
    return found


@functools.lru_cache(1)
def names_in_repository() -> str:
    """The path of every file and folder, one per line; those of C++ files also without their extension."""
    names = set()
    for path in repository_files():
        place = path.relative_to(config.REPOSITORY)
        names |= {place.as_posix(), *(folder.as_posix() for folder in place.parents)}
        if path.suffix in (".h", ".cpp"):
            names.add(place.with_suffix("").as_posix())
    return "\n".join(sorted(names))


@functools.lru_cache(1)
def source_text() -> str:
    """Everything but the documents and this test."""
    texts = [
        path.read_text(encoding="utf-8")
        for path in repository_files() if path.suffix != ".md" and path != Path(__file__).resolve()
    ]
    return "\n".join(texts)


@functools.lru_cache(1)
def source_text_in_lower_case() -> str:
    """The same for names of files, which Windows doesn't tell apart by their capitals."""
    return source_text().lower()


def documents() -> Iterator[tuple[str, str]]:
    """(its place in the repository, its text) of every document."""
    for path in repository_files():
        if path.suffix == ".md":
            yield path.relative_to(config.REPOSITORY).as_posix(), path.read_text(encoding="utf-8")


def spans(text: str) -> set[str]:
    """What stands in backticks, without the blocks of code."""
    return set(SPAN.findall(CODE_BLOCK.sub("", text)))


def anchors(text: str) -> set[str]:
    """What GitHub calls the headings of a page in links."""
    headings = HEADING.findall(CODE_BLOCK.sub("", text))
    return {re.sub(r"[^\w\- ]", "", heading.lower()).replace(" ", "-") for heading in headings}


def is_in_repository(name: str) -> bool:
    """A file or folder has this name, or a path that ends with it."""
    pattern = "[^/\n]*".join(re.escape(part) for part in PLACEHOLDER.split(name))
    return re.search(rf"^(?:.*/)?{pattern}$", names_in_repository(), re.MULTILINE) is not None


def is_in_code(name: str) -> bool:
    """Every part of a path stands in some source file, with its extension or without, in capitals or not."""
    text = source_text_in_lower_case()
    for part in name.lower().split("/"):
        stem = part.rpartition(".")[0] or part
        if not any(all(piece in text for piece in PLACEHOLDER.split(word)) for word in (part, stem)):
            return False
    return True


def help_of(command: str) -> str:
    """What a command says with --help."""
    said = io.StringIO()
    with contextlib.redirect_stdout(said), contextlib.suppress(SystemExit):
        cli.main([command, "--help"])
    return said.getvalue()


class Links(unittest.TestCase):
    """Links from one page to another, or to a place in it."""

    def test_they_lead_somewhere(self) -> None:
        """The file is there, and has the heading. Links to other sites aren't tried."""
        for name, text in documents():
            here = config.REPOSITORY / name
            for link in LINK.findall(CODE_BLOCK.sub("", text)):
                if "://" in link:
                    continue
                file, _, anchor = link.partition("#")
                target = here.parent / file if file else here
                with self.subTest(document=name, link=link):
                    self.assertTrue(target.exists())
                    if anchor:
                        self.assertIn(anchor, anchors(target.read_text(encoding="utf-8")))


class Names(unittest.TestCase):
    """Names in backticks, and commands."""

    def test_files(self) -> None:
        """They are in the repository, or some source file writes or reads them."""
        for document, text in documents():
            for span in spans(text) - OTHER_NAMES:
                if FILE.fullmatch(span):
                    name = span.replace("\\", "/").strip("/")
                    with self.subTest(document=document, file=span):
                        self.assertTrue(is_in_repository(name) or is_in_code(name))

    def test_identifiers(self) -> None:
        """Functions, types, settings, columns of tables: some source file has the word."""
        for document, text in documents():
            for span in spans(text) - OTHER_NAMES:
                if IDENTIFIER.fullmatch(span):
                    for word in span.split("::"):
                        with self.subTest(document=document, name=span):
                            self.assertTrue(re.search(rf"\b{word}\b", source_text()))

    def test_settings(self) -> None:
        """A setting that is named with a value is in ScreenPresence.ini."""
        known = settings_file.usual_values()
        for document, text in documents():
            for span in spans(text):
                if match := SETTING.fullmatch(span):
                    with self.subTest(document=document, setting=span):
                        self.assertIn(match[1], known)

    def test_how_many_settings(self) -> None:
        """Every page that says how many there are in the menu says the right number."""
        count = len(list(settings.all_settings()))
        for document, text in documents():
            for number in re.findall(r"(\d+) settings", text):
                with self.subTest(document=document):
                    self.assertEqual(int(number), count)

    def test_commands(self) -> None:
        """The command line has them, and their steps."""
        helps = {command: help_of(command) for command in WITH_STEPS}
        for document, text in documents():
            for command, step in COMMAND.findall(text):
                with self.subTest(document=document, command=f"{command} {step}"):
                    self.assertIn(command.strip("`.,;:)"), cli.COMMANDS)
                    if step and command in helps:
                        self.assertRegex(helps[command], rf"(?m)^ +{step}\b")

    def test_modules_and_options(self) -> None:
        """python -m finds the module, and some tool reads the option."""
        for document, text in documents():
            for module in MODULE.findall(text):
                with self.subTest(document=document, module=module):
                    self.assertIsNotNone(importlib.util.find_spec(module))
            for option in set(OPTION.findall(text)) - {"--help"}:
                with self.subTest(document=document, option=option):
                    self.assertTrue(f'"{option}"' in source_text())


if __name__ == "__main__":
    unittest.main()
