# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Catches every key and every movement of the mouse before another program gets it, and asks key_gate.py about it.

This is done with two of Windows' hooks. Windows takes a hook away without a word if it answers later than about a fifth
of a second a few times. So the hooks have a thread that does nothing else, and they are set anew every second. If this
program ends in any way, Windows removes them.
"""
from __future__ import annotations

import ctypes
import threading
import time
from ctypes import wintypes

from .key_gate import LEFT_BUTTON, MIDDLE_BUTTON, RIGHT_BUTTON, SIDE_BUTTON, KeyGate
from .windows import kernel32, user32

WH_KEYBOARD_LL, WH_MOUSE_LL = 13, 14        # the two kinds of hooks
HC_ACTION = 0                               # there is something to decide
WM_KEYDOWN, WM_SYSKEYDOWN = 0x0100, 0x0104
MADE_BY_PROGRAM_KEY = 0x10                  # LLKHF_INJECTED
MADE_BY_PROGRAM_MOUSE = 0x01                # LLMHF_INJECTED
ALL_EVENTS = 0x04FF                         # QS_ALLINPUT
REMOVE_MESSAGE = 1                          # PM_REMOVE
MOUSE_BUTTONS = {                           # message: (button, whether it goes down)
    0x0201: (LEFT_BUTTON, True), 0x0202: (LEFT_BUTTON, False),
    0x0204: (RIGHT_BUTTON, True), 0x0205: (RIGHT_BUTTON, False),
    0x0207: (MIDDLE_BUTTON, True), 0x0208: (MIDDLE_BUTTON, False),
    0x020B: (SIDE_BUTTON, True), 0x020C: (SIDE_BUTTON, False),
}
SET_ANEW_EVERY_S = 1.0
LOOK_EVERY_MS = 50
STARTS_WITHIN_S = 5.0
ENDS_WITHIN_S = 3.0

LRESULT = ctypes.c_ssize_t
HOOK_FUNCTION = ctypes.WINFUNCTYPE(LRESULT, ctypes.c_int, wintypes.WPARAM, wintypes.LPARAM)


class KeyboardEvent(ctypes.Structure):
    """Windows' KBDLLHOOKSTRUCT."""

    _fields_ = [
        ("code", wintypes.DWORD),
        ("scan_code", wintypes.DWORD),
        ("flags", wintypes.DWORD),
        ("time", wintypes.DWORD),
        ("extra", ctypes.c_void_p),
    ]


class MouseEvent(ctypes.Structure):
    """Windows' MSLLHOOKSTRUCT."""

    _fields_ = [
        ("position", wintypes.POINT),
        ("data", wintypes.DWORD),
        ("flags", wintypes.DWORD),
        ("time", wintypes.DWORD),
        ("extra", ctypes.c_void_p),
    ]


user32.SetWindowsHookExW.argtypes = [ctypes.c_int, HOOK_FUNCTION, wintypes.HINSTANCE, wintypes.DWORD]
user32.SetWindowsHookExW.restype = wintypes.HHOOK
user32.CallNextHookEx.argtypes = [wintypes.HHOOK, ctypes.c_int, wintypes.WPARAM, wintypes.LPARAM]
user32.CallNextHookEx.restype = LRESULT
user32.UnhookWindowsHookEx.argtypes = [wintypes.HHOOK]
kernel32.GetModuleHandleW.argtypes = [wintypes.LPCWSTR]
kernel32.GetModuleHandleW.restype = wintypes.HMODULE


class HooksRefused(RuntimeError):
    """Windows doesn't let this program catch keys and mouse, or not any more."""


class InputHooks:
    """Asks the gate about every key and every movement of the mouse, from watch() to let_go().

    Before the gate is closed, everything passes and is only watched. Keys that a program makes up always pass, but the
    ways out count with them too: whoever controls the computer from a distance has no others.
    """

    def __init__(self) -> None:
        self.gate = KeyGate()
        self._answered = threading.Event()      # Windows has set the hooks, or has refused to
        self._ending = threading.Event()
        self._thread: threading.Thread | None = None
        self._problem: OSError | None = None
        # Windows keeps only an address: these two have to live as long as the hooks.
        self._functions = (
            (WH_KEYBOARD_LL, HOOK_FUNCTION(self._on_key)),
            (WH_MOUSE_LL, HOOK_FUNCTION(self._on_mouse)),
        )

    def watch(self) -> None:
        """Begins. Raises HooksRefused if Windows doesn't allow it."""
        self._thread = threading.Thread(target=self._run, daemon=True)
        self._thread.start()
        if not self._answered.wait(STARTS_WITHIN_S):
            raise HooksRefused(f"Windows has not set the hooks within {STARTS_WITHIN_S:.0f} s")
        self.check()

    def check(self) -> None:
        """Raises HooksRefused if Windows has refused the hooks since: they are set anew all the time."""
        if self._problem:
            raise HooksRefused(f"Windows has refused the hooks: {self._problem}") from self._problem

    def let_go(self) -> None:
        """Ends."""
        self._ending.set()
        if self._thread and self._answered.is_set():
            self._thread.join(ENDS_WITHIN_S)

    def _on_key(self, code: int, message: int, data: int) -> int:
        """Windows calls this for every key. A result other than 0: nobody gets it."""
        if code == HC_ACTION:
            event = ctypes.cast(data, ctypes.POINTER(KeyboardEvent)).contents
            is_down = message in (WM_KEYDOWN, WM_SYSKEYDOWN)
            is_kept_away = self.gate.key(event.code, is_down)
            if is_kept_away and not event.flags & MADE_BY_PROGRAM_KEY:
                return 1
        return user32.CallNextHookEx(None, code, message, data)

    def _on_mouse(self, code: int, message: int, data: int) -> int:
        """Windows calls this for every movement and button of the mouse."""
        if code == HC_ACTION:
            event = ctypes.cast(data, ctypes.POINTER(MouseEvent)).contents
            if not event.flags & MADE_BY_PROGRAM_MOUSE:
                button = MOUSE_BUTTONS.get(message)     # None: a movement or the wheel
                if self.gate.button(*button) if button else self.gate.is_closed:
                    return 1
        return user32.CallNextHookEx(None, code, message, data)

    def _set(self) -> list[int]:
        """Sets both hooks."""
        module = kernel32.GetModuleHandleW(None)
        hooks = []
        for kind, function in self._functions:
            hook = user32.SetWindowsHookExW(kind, function, module, 0)
            if not hook:
                _remove(hooks)
                raise ctypes.WinError(ctypes.get_last_error())
            hooks.append(hook)
        return hooks

    def _run(self) -> None:
        """The hooks' own thread: it only waits, and Windows calls the functions while it does."""
        hooks: list[int] = []
        set_anew_at = 0.0
        message = wintypes.MSG()
        try:
            while not self._ending.is_set():
                if time.monotonic() >= set_anew_at:
                    set_anew_at = time.monotonic() + SET_ANEW_EVERY_S
                    old = hooks
                    hooks = self._set()         # the new ones first: there is no moment without any
                    _remove(old)
                    self._answered.set()
                user32.MsgWaitForMultipleObjects(0, None, False, LOOK_EVERY_MS, ALL_EVENTS)
                while user32.PeekMessageW(ctypes.byref(message), None, 0, 0, REMOVE_MESSAGE):
                    pass
        except OSError as problem:
            self._problem = problem
        finally:
            _remove(hooks)
            self._answered.set()


def _remove(hooks: list[int]) -> None:
    """Takes hooks away."""
    for hook in hooks:
        user32.UnhookWindowsHookEx(hook)
