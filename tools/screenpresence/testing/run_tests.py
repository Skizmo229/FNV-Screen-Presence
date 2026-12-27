# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Runs the tests that need no game: the unit tests of the tools, and the plugin's own tests against a made-up game.

    python tools/sp.py test                         all of them, about ten minutes
    python tools/sp.py test --only tools group      only those whose names begin with one of these words
    python tools/sp.py test --list                  says which there are

What the plugin's tests need is put beside their programs in build/tests: the face files, and ScreenPresence.ini with
the keys for testing and the workspace's videos. The settings as they are delivered go into the folder above it:
build/ScreenPresence.ini, build/MCM and build/Config/ScreenPresenceMenu.ini.

Every test runs in a folder of its own, build/test-results/<name>, which keeps what it said (output.txt), the plugin's
log and the films it made. A test passes if it ends well and no check failed. Tests that need Mr. House's videos are
left out if there is no workspace.

Before: python tools/sp.py faces all, cameras. The test programs are built anew each time, unless --no-build is there.
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import time
from collections.abc import Sequence
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
from pathlib import Path

from .. import config, plugin_build
from ..packaging import NotReady, menu, mod_folder, settings_file
from .plugin_tests import TESTS, PluginTest

PROGRAMS = config.BUILD / "tests"
RESULTS = config.BUILD / "test-results"
PLUGIN_TESTS = config.REPOSITORY / "tests" / "plugin"
TOOL_TESTS = config.REPOSITORY / "tests" / "tools"
TOOLS = "tools"                 # the name of the unit tests of the tools, for --only
TIMEOUT_S = 300                 # the longest test takes about two minutes
AT_ONCE = 4                     # more at once and the tests that measure time get in each other's way
OUTPUT = "output.txt"
PASSED_CHECK, FAILED_CHECK = "ok", "FAIL"       # how a program's line about a check begins
ALL_PASSED = "ALL OK"
TIMING = "time taken"           # a program's line about how long the plugin needs for a frame


@dataclass(frozen=True)
class Result:
    """How a test went."""

    name: str
    passed: bool
    checks: int                 # so many were made
    seconds: float
    failures: list[str] = field(default_factory=list)       # what the program said about the ones that failed
    timings: list[str] = field(default_factory=list)

    def summary(self) -> str:
        """A line for the list, and one more for each failure."""
        lines = [f"{'passed' if self.passed else 'FAILED'}  {self.name:22}{self.checks:4} checks {self.seconds:6.0f} s"]
        lines += [f"            {failure}" for failure in self.failures]
        if not self.passed:
            lines.append(f"            see {RESULTS / self.name / OUTPUT}")
        return "\n".join(lines)


def _place(source: Path, target: Path) -> None:
    """Puts a big file somewhere else as well: as a second name for the same file where that is possible."""
    if target.exists() and target.samefile(source):
        return
    target.unlink(missing_ok=True)
    try:
        os.link(source, target)
    except OSError:
        shutil.copy2(source, target)


def _workspace() -> Path | None:
    """The workspace, if there is one."""
    try:
        return config.workspace()
    except config.NotConfigured:
        return None


def prepare(workspace: Path | None) -> None:
    """Puts everything the plugin's tests read where they look for it."""
    PROGRAMS.mkdir(parents=True, exist_ok=True)
    missing = [name for name in mod_folder.FACE_FILES if not (config.FACE_FILES / name).is_file()]
    if missing:
        raise NotReady(f"{config.FACE_FILES} lacks {', '.join(missing)}: python tools/sp.py faces all, and cameras")
    for name in mod_folder.FACE_FILES:
        _place(config.FACE_FILES / name, PROGRAMS / name)
    delivered = settings_file.read_text()
    folders = settings_file.workspace_folders(workspace) if workspace else {}
    settings_file.write(PROGRAMS / settings_file.NAME, settings_file.for_testing(delivered, folders))
    settings_file.write(config.BUILD / settings_file.NAME, delivered)
    menu.write(config.BUILD)


def command_line(test: PluginTest, here: Path, workspace: Path | None) -> list[str]:
    """The program and its arguments, with the folders filled in."""
    folders = {"tests": PROGRAMS, "sources": PLUGIN_TESTS, "here": here}
    if workspace:
        videos = settings_file.workspace_folders(workspace)
        folders |= {"clips": videos["ClipDir"], "dam": videos["DamClipDir"]}
    return [str(PROGRAMS / test.program), *(argument.format_map(folders) for argument in test.arguments)]


def _run(name: str, command: Sequence[str], here: Path) -> tuple[int, float, list[str]]:
    """Runs a program in its folder; its exit code, how many seconds it took, and the lines it printed."""
    started = time.monotonic()
    with open(RESULTS / name / OUTPUT, "wb") as output:
        try:
            process = subprocess.run(
                command, cwd=here, stdin=subprocess.DEVNULL, stdout=output, stderr=subprocess.STDOUT,
                timeout=TIMEOUT_S, check=False, creationflags=subprocess.CREATE_NO_WINDOW,
            )
            code = process.returncode
        except subprocess.TimeoutExpired:
            code = -1
            output.write(f"\n{FAILED_CHECK}  it wasn't done after {TIMEOUT_S} seconds\n".encode())
    text = (RESULTS / name / OUTPUT).read_text(encoding="utf-8", errors="replace")
    return code, time.monotonic() - started, text.splitlines()


def run_plugin_test(test: PluginTest, workspace: Path | None) -> Result:
    """Runs one of the plugin's tests."""
    here = _fresh_folder(test.name)
    code, seconds, lines = _run(test.name, command_line(test, here, workspace), here)
    failures = [line for line in lines if line.startswith(FAILED_CHECK)]
    complete = any(ALL_PASSED in line for line in lines)
    if not failures and not (complete and code == 0):
        failures = [f"it stopped with exit code {code}"]
    checks = sum(line.startswith((PASSED_CHECK, FAILED_CHECK)) for line in lines)
    timings = [line.strip() for line in lines if TIMING in line]
    return Result(test.name, not failures, checks, seconds, failures, timings)


def run_tool_tests() -> Result:
    """Runs the unit tests of the tools."""
    _fresh_folder(TOOLS)
    command = [sys.executable, "-B", "-m", "unittest", "discover", "-v", "-s", str(TOOL_TESTS)]
    code, seconds, lines = _run(TOOLS, command, config.REPOSITORY / "tools")
    failures = [line for line in lines if line.startswith(("FAIL:", "ERROR:"))]
    checks = sum(line.endswith("... ok") for line in lines) + len(failures)
    return Result(TOOLS, code == 0, checks, seconds, failures)


def _fresh_folder(name: str) -> Path:
    """An empty folder for a test's results."""
    folder = RESULTS / name
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    return folder


def _chosen(tests: Sequence[PluginTest], workspace: Path | None) -> list[PluginTest]:
    """The ones that can run here; says which are left out."""
    left_out = [test.name for test in tests if test.needs_videos and not workspace]
    if left_out:
        print(f"without a workspace there are no videos for: {', '.join(left_out)}")
    programs = {test.program for test in tests}
    missing = [name for name in sorted(programs) if not (PROGRAMS / name).is_file()]
    if missing:
        raise NotReady(f"{PROGRAMS} lacks {', '.join(missing)}: python tools/sp.py build")
    return [test for test in tests if test.name not in left_out]


def run(tests: Sequence[PluginTest], with_tools: bool, at_once: int) -> list[Result]:
    """Runs the tests, so many at once, and says how each one went as soon as it is done."""
    results = []
    if with_tools:
        results.append(run_tool_tests())
        print(results[-1].summary(), flush=True)
    if not tests:
        return results
    workspace = _workspace()
    prepare(workspace)
    chosen = _chosen(tests, workspace)
    with ThreadPoolExecutor(at_once) as pool:
        jobs = [pool.submit(run_plugin_test, test, workspace) for test in chosen]
        for job in jobs:
            results.append(job.result())
            print(results[-1].summary(), flush=True)
    return results


def _options(arguments: Sequence[str] | None) -> argparse.Namespace:
    """Reads the command line."""
    parser = argparse.ArgumentParser(
        prog="python tools/sp.py test", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("--only", nargs="+", metavar="NAME", help="only the tests whose names begin with one of these")
    parser.add_argument("--list", action="store_true", help="say which tests there are")
    parser.add_argument("--no-build", action="store_true", help="run the test programs as they are")
    parser.add_argument("--at-once", type=int, default=AT_ONCE, metavar="N", help=f"so many at once (usual: {AT_ONCE})")
    return parser.parse_args(arguments)


def main(arguments: Sequence[str] | None = None) -> None:
    """Runs the tests; the exit code is 1 if one of them failed."""
    options = _options(arguments)
    beginnings = tuple(options.only or [""])
    tests = [test for test in TESTS if test.name.startswith(beginnings)]
    with_tools = TOOLS.startswith(beginnings)
    if not tests and not with_tools:
        raise SystemExit("No test has a name that begins like this: see --list.")
    if options.list:
        print(f"{TOOLS:22}the unit tests of the tools")
        for test in TESTS:
            print(f"{test.name:22}{test.what}")
        return
    if tests and not options.no_build:
        plugin_build.main(["-Target", "Tests"])
    results = run(tests, with_tools, options.at_once)
    timings = [f"{result.name:22}{timing}" for result in results for timing in result.timings]
    if timings:
        print("\nHow long the plugin needs for a frame:\n" + "\n".join(timings))
    failed = [result.name for result in results if not result.passed]
    print(f"\n{len(results) - len(failed)} of {len(results)} tests passed")
    if failed:
        raise SystemExit(f"FAILED: {', '.join(failed)}")
