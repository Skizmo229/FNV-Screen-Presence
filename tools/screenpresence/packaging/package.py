# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Writes the two downloads into dist/, checks what goes into them, and tries out what came out.

    ScreenPresence-<version>.zip                the plugin, the drawn faces, the settings, the menu
    ScreenPresence-MrHouseVideos-<version>.zip  Mr. House's videos; without them he keeps his still picture

Both are laid out like the game's Data folder, which is what mod managers install from. They are made from a clean copy
of the mod in build/package, never from build/mod with its settings for testing. Nothing is packed when a part is
missing or out of date, or when a file names a folder of this computer. At the end the archives are unpacked as a mod
manager would do it, and a test program reads the mod the way the plugin does.

    python tools/sp.py package              both
    python tools/sp.py package --main       only the first one

Before: python tools/sp.py build, faces all, cameras; for the videos also house (docs/MAKING-VIDEOS.md).
"""
from __future__ import annotations

import argparse
import json
import shutil
import subprocess
import zipfile
from collections.abc import Iterator, Mapping, Sequence
from pathlib import Path

from .. import config
from ..faces.characters import CHARACTERS
from . import NotReady, mod_folder, private_names, settings_file, videos

VERSION = "1.0.4"       # of the downloads; the plugin writes the same into its log
MAIN_ARCHIVE = config.DIST / f"ScreenPresence-{VERSION}.zip"
VIDEO_ARCHIVE = config.DIST / f"ScreenPresence-MrHouseVideos-{VERSION}.zip"
CLEAN_COPY = config.BUILD / "package" / "mod"
UNPACKED = config.BUILD / "package" / "unpacked"
TEST_PROGRAM = config.BUILD / "tests" / "robot_tests.exe"
SOURCE_FILES = ("*.cpp", "*.h", "*.def")
LOG_GREETING = f"ScreenPresence {VERSION} loaded"      # the first line of the plugin's log
APPROVED_LINES = "approved.json"        # in a face's folder of the workspace: the lines that were watched and judged
BEST_COMPRESSION = 9


def _check_plugin(plugin: Path) -> None:
    """The plugin was built from the sources as they are now, and says the version of the download."""
    sources = [path for pattern in SOURCE_FILES for path in config.PLUGIN.rglob(pattern)]
    newest = max(sources, key=lambda path: path.stat().st_mtime)
    if plugin.stat().st_mtime < newest.stat().st_mtime:
        raise NotReady(f"{plugin} is older than {newest}: python tools/sp.py build")
    if LOG_GREETING.encode() not in plugin.read_bytes():
        raise NotReady(f'{plugin} doesn\'t say "{LOG_GREETING}": the versions in the plugin and in packaging differ')


def _name_in_face_file(line: str) -> bytes:
    """How the voice file of a line ("11a9e7_1") ends, as the face file has it."""
    form_id, response = line.split("_")
    return f"_{int(form_id, 16):08x}_{response}\0".encode()


def _check_lines(face_files: Path) -> None:
    """Every line that was approved is in the file of its face."""
    for character in CHARACTERS.values():
        approved = character.workspace_folder / APPROVED_LINES
        if character.voice is None or not approved.exists():
            continue
        contents = (face_files / character.face_file).read_bytes().lower()
        lines = json.loads(approved.read_text(encoding="utf-8"))
        missing = [line for line in lines if _name_in_face_file(line) not in contents]
        if missing:
            raise NotReady(f"{character.face_file} lacks {len(missing)} approved lines, the first is {missing[0]}")


def _files_in(folder: Path) -> dict[Path, Path]:
    """{its place in the archive: where it is} of every file in a folder."""
    return {path.relative_to(folder): path for path in sorted(folder.rglob("*")) if path.is_file()}


def write_archive(files: Mapping[Path, Path], archive: Path) -> None:
    """Packs files. The archive appears under its name only when it is complete."""
    archive.parent.mkdir(parents=True, exist_ok=True)
    unfinished = archive.with_suffix(".unfinished")
    with zipfile.ZipFile(unfinished, "w", zipfile.ZIP_DEFLATED, compresslevel=BEST_COMPRESSION) as target:
        for place, source in files.items():
            # a video doesn't get any smaller
            method = zipfile.ZIP_STORED if source.suffix == ".mp4" else zipfile.ZIP_DEFLATED
            target.write(source, place.as_posix(), method)
    unfinished.replace(archive)
    print(f"{archive}: {archive.stat().st_size / 1e6:.0f} MB")


def try_out(archives: Sequence[Path]) -> None:
    """Unpacks the archives into one folder, puts the test program where the plugin is, and lets it look and play."""
    if not TEST_PROGRAM.exists():
        raise NotReady(f"{TEST_PROGRAM}, which tries out the packed mod, isn't there: python tools/sp.py build")
    shutil.rmtree(UNPACKED, ignore_errors=True)
    for archive in archives:
        with zipfile.ZipFile(archive) as source:
            source.extractall(UNPACKED)     # this also compares every file's checksum
    plugins = UNPACKED / mod_folder.PLUGINS
    program = shutil.copy2(TEST_PROGRAM, plugins)
    what = "videos" if len(archives) > 1 else "main"
    result = subprocess.run(
        [str(program), "packed", what], cwd=plugins, capture_output=True, text=True, check=False,
        creationflags=subprocess.CREATE_NO_WINDOW,
    )
    print(result.stdout.strip())
    if result.returncode or "ALL OK" not in result.stdout:
        names = " and ".join(archive.name for archive in archives)
        raise NotReady(f"{names} must not be published: unpacked as in {UNPACKED}, it doesn't work")
    shutil.rmtree(UNPACKED)


def main_files(sources: mod_folder.Sources) -> dict[Path, Path]:
    """The files of the first download, checked, from a clean copy of the mod."""
    shutil.rmtree(CLEAN_COPY, ignore_errors=True)
    mod_folder.put_together(CLEAN_COPY, sources, settings_file.for_players(settings_file.read_text()))
    _check_plugin(sources.plugin)
    _check_lines(sources.face_files)
    return _checked(_files_in(CLEAN_COPY))


def video_files(where: videos.VideoFolders) -> dict[Path, Path]:
    """The files of the second download, checked."""
    videos.check(where)
    return _checked(videos.files(where.small))


def _checked(files: dict[Path, Path]) -> dict[Path, Path]:
    """The same files, once it is sure that none of them names this computer."""
    private_names.check(files.values(), private_names.names_of_this_computer())
    return files


def _downloads(only_main: bool) -> Iterator[tuple[Path, dict[Path, Path]]]:
    """(archive, its files) of each download."""
    yield MAIN_ARCHIVE, main_files(mod_folder.built())
    if not only_main:
        yield VIDEO_ARCHIVE, video_files(videos.of_workspace())


def main(arguments: Sequence[str] | None = None) -> None:
    """Writes the downloads and tries them out."""
    parser = argparse.ArgumentParser(
        prog="python tools/sp.py package", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("--main", action="store_true", help="only the first download, without the videos")
    options = parser.parse_args(arguments)
    written: list[Path] = []
    for archive, files in _downloads(options.main):
        write_archive(files, archive)
        written.append(archive)
        try_out(written)
    print("packed and tried out")
