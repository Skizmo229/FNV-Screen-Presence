# Contributing to Screen Presence

This page is for anyone who reports a problem with Screen Presence or changes its code: what to send with a report, the
conventions the code follows, and what to check before a pull request.

## Reporting a problem

Open an issue and include:

- `ScreenPresence.log` from the game folder (the one that holds `FalloutNV.exe`; with Mod Organizer 2, the folder of the
  copy of the game that it runs). It says which screens were found, what was played, and what went wrong.
- Your game release (Steam, GOG, ...), your xNVSE version and your list of mods.
- Where it happened: which robot or screen, what they said, and what you did just before.
- For a picture that looks wrong, a screenshot, and which other mods change textures of the Lucky 38 or of the
  Securitrons.
- For a crash, the crash log, if you use a crash logger.

Please do not attach game files (textures, voices, archives, saves). Logs can contain folder paths from your PC, which
may include your Windows user name; remove anything you prefer not to share.

## Code conventions

They keep the code readable for someone who meets it for the first time. [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)
says how the parts fit together, [docs/GLOSSARY.md](docs/GLOSSARY.md) what the names mean, and
[docs/BUILDING.md](docs/BUILDING.md) how to build and test.

### Every file

- **The licence header** comes first, with `//` in C++ and `#` in Python, PowerShell and configuration files. Documents,
  JSON and CSV files go without:

  ```
  // SPDX-License-Identifier: GPL-3.0-or-later
  // Copyright (C) 2026 Screen Presence contributors
  ```

  The one exception is `plugin/ScreenPresence/src/nvse/nvse_plugin_api.h`, which holds declarations of xNVSE.
- **A header that says what the file does and where it fits**, under the licence lines: the file's one job, who uses it,
  and what it reads or writes. In Python it is the module docstring, in C++ a `//` block, in PowerShell the
  comment-based help. A `.h` describes the interface, its `.cpp` what is worth knowing about the implementation.
- **One job per file, one job per function.** A function over about 50 lines is split into named steps, so that the
  function that calls them reads as the list of steps. A flat table, or one straight sequence that reads better whole,
  may stay longer; say so in its comment.
- **Lines at most 120 characters**, a tab counting 4. Markdown tables and data files are the exception.
- **One statement per line.** No comma operator to join statements, no two statements after an `if`. A short guard
  clause on one line is fine: `if (!screen) return false;`
- **Names say what things are**, in whole words. The same thing has the same name everywhere
  ([docs/GLOSSARY.md](docs/GLOSSARY.md)). Single letters only for an index, a coordinate or a few lines of maths.
- **Units in names** where they are not obvious: `Seconds` or `_s`, `Ms` or `_ms`, `Percent`, `_deg`. Lengths in the
  game's own units carry no suffix.
- **Named constants**, not numbers in the code. A constant that was measured or chosen says so.
- **Comments say why**, not what the next line does. A fact about the engine names its source and says whether it was
  seen in the game or is assumed.
- **Plain English, present tense, short sentences.** Comments and documents describe the code as it is. What it was
  before, and who asked for a change, belongs in the commit message or the changelog.
- **Nothing of anybody's computer**: no folder paths, names or accounts. `local.toml` holds those, and is not in git.

### C++ (the plugin and its tests)

- C++17, MSVC (Visual Studio 2022 or newer), Win32. Tabs for indentation, braces on their own lines.
- `PascalCase` for types and functions, `camelCase` for locals and members, a trailing underscore for private members,
  `kPascalCase` for constants, `g_` for the few objects that live as long as the game.
- A header declares, its `.cpp` defines. Templates, constants and one-line functions may stay in the header.
- **Every number of the engine** (an address, a virtual table, an offset, a form id, a bit) is a named constant in
  `src/engine/`, with its source. Code outside `src/engine/` reads the game's memory only through the functions there.
- **The mod patches no code of the game.** It changes data the game reads (a texture's picture, a controller's target),
  and puts everything back when it lets go of it.
- **Reads of the game's memory** run inside a structured exception guard where the object may be gone.
- **The game's thread never waits.** Decoding and drawing happen on threads of their own; the frame function takes what
  is ready. A lock is held only to swap a buffer.
- Every function declared in a header has a comment: what it does, which thread calls it if that is not the game's, and
  what its numbers mean.

### Python (the tools)

- Python 3.11. Every module starts with `from __future__ import annotations` after its docstring.
- **Type hints** on every function's parameters and return value, and **a docstring** on every module, class and
  function (one line is enough when the name and the hints say the rest). Special methods like `__init__` and small
  functions inside another one may go without a docstring.
- Records that one function hands to another are dataclasses or named tuples, not bare tuples or dicts.
- `snake_case` for functions and variables, `CapWords` for classes, `UPPER_CASE` for constants, a leading `_` for what
  is private to a module. No `global` statements; state lives in an object.
- Imports in three groups (standard library, third party, this package), each sorted; no `import *`, no changes to
  `sys.path`.
- Paths come from `screenpresence.config`; use `pathlib`.
- **The output is byte for byte part of the behaviour.** A readability change must not reorder floating-point
  arithmetic, change a numpy type, or change the order in which things are drawn or written. Compare the files made
  before and after.

### PowerShell

- Windows PowerShell 5.1, comment-based help, `Verb-Noun` functions, full cmdlet names. Short and few: anything longer
  is Python.

### Documents

- `README.md` is for players. Everything for contributors goes here and into `docs/`.
- One sentence at the top says what the document is for. GitHub-flavoured markdown, relative links.
- Quote settings, file names and messages exactly as the code writes them. `docs/SETTINGS.md` is generated, with
  `python tools/sp.py menu docs`.

## Before you open a pull request

- The plugin builds without warnings, and the tests pass: `python tools/sp.py test`.
- A change that players notice has a line under "Unreleased" in [CHANGELOG.md](CHANGELOG.md).
- A new setting is in `ScreenPresence.ini`, in the menu's table and in `docs/SETTINGS.md`; a test compares them.
- A change to what is seen in the game has been looked at in the game. Say with which release and which mods.

## Licence

Screen Presence is licensed under the GNU General Public License, version 3 or (at your option) any later version
([LICENSE](LICENSE)). By contributing, you agree that your contribution is licensed under the same terms
(GPL-3.0-or-later). Only submit code you have the right to license this way. Facts about the engine (addresses, layouts)
may come from anywhere; code of other projects may not, unless its licence is compatible and the file names the source.
