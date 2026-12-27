# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""What the filming needs of Windows itself: processes, their windows, and what is on the screen."""
from __future__ import annotations

import ctypes
import re
import subprocess
from ctypes import wintypes
from pathlib import Path
from typing import NamedTuple

QUERY_LIMITED_INFORMATION = 0x1000          # for OpenProcess
STILL_ACTIVE = 259                          # the exit code of a process that hasn't ended
LONGEST_PATH = 600

WM_CLOSE = 0x0010
GWL_STYLE = -16
GWL_EXSTYLE = -20
WINDOW_WITH_FRAME = 0x00CF0000              # WS_OVERLAPPEDWINDOW: caption, frame and buttons
PASSES_CLICKS_ON = 0x20                     # WS_EX_TRANSPARENT
NOT_IN_TASK_BAR = 0x80                      # WS_EX_TOOLWINDOW
NEVER_IN_FRONT = 0x08000000                 # WS_EX_NOACTIVATE
KEEPS_ITS_LAYER = 0x04                      # SWP_NOZORDER
FRAME_CHANGED = 0x20                        # SWP_FRAMECHANGED
SHOWN = 0x40                                # SWP_SHOWWINDOW
SCREEN_WIDTH = 0                            # SM_CXSCREEN
READ_OBJECTS = 1                            # DESKTOP_READOBJECTS

ENUM_WINDOWS_CALLBACK = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

user32 = ctypes.WinDLL("user32", use_last_error=True)
kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)

kernel32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
kernel32.OpenProcess.restype = wintypes.HANDLE
kernel32.CloseHandle.argtypes = [wintypes.HANDLE]
kernel32.GetExitCodeProcess.argtypes = [wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD)]
kernel32.QueryFullProcessImageNameW.argtypes = [
    wintypes.HANDLE, wintypes.DWORD, wintypes.LPWSTR, ctypes.POINTER(wintypes.DWORD),
]
user32.EnumWindows.argtypes = [ENUM_WINDOWS_CALLBACK, wintypes.LPARAM]
user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
user32.IsWindowVisible.argtypes = [wintypes.HWND]
user32.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
user32.GetClientRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
user32.GetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int]
user32.GetWindowLongW.restype = wintypes.LONG
user32.SetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int, wintypes.LONG]
user32.SetWindowPos.argtypes = [wintypes.HWND, wintypes.HWND, *[ctypes.c_int] * 4, wintypes.UINT]
user32.SetForegroundWindow.argtypes = [wintypes.HWND]
user32.GetForegroundWindow.restype = wintypes.HWND
user32.GetParent.argtypes = [wintypes.HWND]
user32.GetParent.restype = wintypes.HWND
user32.OpenInputDesktop.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
user32.OpenInputDesktop.restype = wintypes.HANDLE
user32.CloseDesktop.argtypes = [wintypes.HANDLE]


class Size(NamedTuple):
    """The size of a picture or window."""

    width: int
    height: int


def use_real_pixels() -> None:
    """Sizes and places are then those of the screen, also where Windows enlarges everything. Once per program."""
    user32.SetProcessDPIAware()


# ---------------------------------------------------------------- processes

def process_named(program: str) -> int:
    """The number of the running process with this program file, 0 if there is none."""
    command = ["tasklist", "/FI", f"IMAGENAME eq {program}", "/NH", "/FO", "CSV"]
    result = subprocess.run(
        command, capture_output=True, text=True, check=False, creationflags=subprocess.CREATE_NO_WINDOW
    )
    match = re.search(rf'"{re.escape(program)}","(\d+)"', result.stdout, re.IGNORECASE)
    return int(match.group(1)) if match else 0


def program_of(process: int) -> Path | None:
    """The program file of a running process; None if there is none with that number, or if it can't be told."""
    handle = kernel32.OpenProcess(QUERY_LIMITED_INFORMATION, False, process)
    if not handle:
        return None
    try:
        name = ctypes.create_unicode_buffer(LONGEST_PATH)
        length = wintypes.DWORD(LONGEST_PATH)
        exit_code = wintypes.DWORD(0)
        found = kernel32.QueryFullProcessImageNameW(handle, 0, name, ctypes.byref(length))
        kernel32.GetExitCodeProcess(handle, ctypes.byref(exit_code))
    finally:
        kernel32.CloseHandle(handle)
    return Path(name.value) if found and exit_code.value == STILL_ACTIVE else None


def start_hidden(command: list[str] | str, folder: Path) -> int:
    """Starts a program that goes on by itself when this one ends; its process number."""
    return subprocess.Popen(
        command, cwd=folder, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
        creationflags=subprocess.CREATE_NEW_PROCESS_GROUP,
    ).pid


def end_process(process: int, by_force: bool) -> None:
    """Asks a process to end, or ends it."""
    force = ["/F"] if by_force else []
    subprocess.run(["taskkill", *force, "/PID", str(process)], capture_output=True, check=False)


# ---------------------------------------------------------------- windows

def _process_of(window: int | None) -> int:
    """The process a window belongs to."""
    process = wintypes.DWORD()
    user32.GetWindowThreadProcessId(window, ctypes.byref(process))
    return process.value


def windows_of(process: int) -> list[int]:
    """The visible windows of a process."""
    found = []

    def look_at(window: int, _: int) -> bool:
        if _process_of(window) == process and user32.IsWindowVisible(window):
            found.append(window)
        return True

    user32.EnumWindows(ENUM_WINDOWS_CALLBACK(look_at), 0)
    return found


def process_in_front() -> int:
    """The process whose window is in front."""
    return _process_of(user32.GetForegroundWindow())


def bring_to_front(window: int) -> None:
    """Asks Windows to put a window in front; it may refuse."""
    user32.SetForegroundWindow(window)


def close_window(window: int) -> None:
    """Closes a window as a click on its cross does."""
    user32.PostMessageW(window, WM_CLOSE, 0, 0)


def inner_size(window: int) -> Size:
    """The size of a window without its frame."""
    area = wintypes.RECT()
    user32.GetClientRect(window, ctypes.byref(area))
    return Size(area.right, area.bottom)


def show_without_frame(window: int, size: Size) -> None:
    """Takes a window's frame away, and puts it at the top of the screen, in the middle."""
    style = user32.GetWindowLongW(window, GWL_STYLE) & ~WINDOW_WITH_FRAME
    user32.SetWindowLongW(window, GWL_STYLE, style)
    left = (user32.GetSystemMetrics(SCREEN_WIDTH) - size.width) // 2
    user32.SetWindowPos(window, None, left, 0, size.width, size.height, KEEPS_ITS_LAYER | FRAME_CHANGED | SHOWN)


def make_untouchable(widget: int) -> None:
    """The window of a widget never comes in front, lets clicks through, and isn't in the task bar."""
    window = user32.GetParent(widget) or widget
    style = user32.GetWindowLongW(window, GWL_EXSTYLE)
    user32.SetWindowLongW(window, GWL_EXSTYLE, style | NEVER_IN_FRONT | PASSES_CLICKS_ON | NOT_IN_TASK_BAR)


def shows_its_own_screen() -> bool:
    """Whether Windows shows the screen of Ctrl+Alt+Del or the lock screen: no other program may open that one."""
    desktop = user32.OpenInputDesktop(0, False, READ_OBJECTS)
    if not desktop:
        return True
    user32.CloseDesktop(desktop)
    return False
