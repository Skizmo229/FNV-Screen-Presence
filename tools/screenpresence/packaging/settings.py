# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The table of all settings, with the words that explain them.

PAGES is what the settings menu in the game shows, page by page; FILE_SETTINGS is what only ScreenPresence.ini has.
menu.py and settings_doc.py write their files from here. The usual values are not repeated: they are read from
ScreenPresence.ini (settings_file.py), and check() makes sure that the two fit together.
"""
from __future__ import annotations

from collections.abc import Iterator, Mapping
from dataclasses import dataclass

LINES_PER_PAGE = 36     # so many the Mod Configuration Menu can show


@dataclass(frozen=True)
class Heading:
    """A line of a menu page that only says what the next ones are about."""

    title: str


@dataclass(frozen=True)
class Setting:
    """A setting that the menu shows: its key in ScreenPresence.ini, its name in the menu, and what it does."""

    key: str
    title: str
    text: str

    def problem(self, value: int) -> str:
        """What is wrong with this value of the setting; "" if it can have it."""
        raise NotImplementedError

    def range_text(self) -> str:
        """Which values it takes, in words."""
        raise NotImplementedError

    def menu_value(self, value: int) -> int:
        """How the menu's own file keeps a value of ScreenPresence.ini."""
        return value


@dataclass(frozen=True)
class Switch(Setting):
    """On or off."""

    def problem(self, value: int) -> str:
        """A switch is 0 or 1."""
        return "" if value in (0, 1) else f"{value} is neither 0 nor 1"

    def range_text(self) -> str:
        """Which values it takes, in words."""
        return "0 or 1"


@dataclass(frozen=True)
class Number(Setting):
    """A number on a slider."""

    least: int
    most: int
    step: int
    unit: str

    def problem(self, value: int) -> str:
        """The slider has to be able to stand on the value."""
        if not self.least <= value <= self.most:
            return f"{value} is not between {self.least} and {self.most}"
        if (value - self.least) % self.step:
            return f"{value} can't be reached in steps of {self.step}"
        return ""

    def range_text(self) -> str:
        """Which values it takes, in words."""
        return f"{self.least} to {self.most} {self.unit}"


@dataclass(frozen=True)
class Choice(Setting):
    """One of a list. ScreenPresence.ini counts it from 1, the menu's own file from 0."""

    names: tuple[str, ...]
    file_note: str      # what ScreenPresence.ini can say beyond that

    def problem(self, value: int) -> str:
        """The list has to be long enough."""
        return "" if 1 <= value <= len(self.names) else f"{value} is not in the list"

    def range_text(self) -> str:
        """Which values it takes, in words."""
        return f"1 to {len(self.names)}"

    def menu_value(self, value: int) -> int:
        """Its place in the list, from 0."""
        return value - 1


@dataclass(frozen=True)
class Page:
    """A page of the menu. With two columns its lines go left, right, left, right."""

    title: str
    lines: tuple[Heading | Setting, ...]
    columns: int = 1

    def settings(self) -> Iterator[Setting]:
        """The lines that can be set."""
        return (line for line in self.lines if isinstance(line, Setting))


@dataclass(frozen=True)
class FileSetting:
    """A setting that only ScreenPresence.ini has."""

    key: str
    text: str
    for_testing: bool = False   # it is taken out of the file that players get


def _brightness(key: str, of_what: str) -> Number:
    """The slider beside each face."""
    return Number(
        key, "Brightness", f"The brightness of {of_what}. 100 = normal. Takes effect at once.", 50, 200, 5, "%"
    )


FACES = Page("Faces", columns=2, lines=(
    Switch("AutoPlay", "Mr. House", "His videos play when he speaks. Off: the game's own still picture."),
    Number(
        "VideoDelayMs", "Video delay",
        "Shows Mr. House's video later. Only needed if his lips move ahead of his voice. 0 = no delay.",
        0, 500, 10, "ms",
    ),
    Switch("Victor", "Victor", "His face moves and talks. Off: the game's own still picture."),
    _brightness("VictorBrightness", "his face"),
    Switch("Jane", "Jane", "Her face moves and talks. Off: the game's own still picture."),
    _brightness("JaneBrightness", "her face"),
    Switch("Police", "Police robots", "Their faces move and talk. Off: the game's own still picture."),
    _brightness("PoliceBrightness", "their faces"),
    Switch("Army", "Army robots", "The Securitrons after their upgrade. Off: the game's own still picture."),
    _brightness("ArmyBrightness", "their faces"),
    Switch(
        "YesMan", "Yes Man",
        "On his robots and on the big screen in the penthouse. Off: the game's own still picture.",
    ),
    _brightness("YesManBrightness", "his face"),
    Switch("Muggy", "Muggy", "The little robot in Old World Blues. Off: the game's own still picture."),
    _brightness("MuggyBrightness", "his face"),
    Switch(
        "BrokenRobots", "Broken Securitrons",
        "The berserk and damaged ones in Old World Blues: their pictures flicker.",
    ),
    _brightness("BrokenRobotsBrightness", "their pictures"),
))

SCREEN_EFFECTS = Page("Screen effects", (
    Switch(
        "ScreenEffects", "All screen effects",
        "Off: nothing on any screen flickers, slips, tears, rolls or shows snow, whatever is set below.",
    ),
    Heading("Random glitches"),
    Switch(
        "ScreenGlitches", "Play them",
        "Now and then a robot's picture slips or rolls, or its light drops. All three take a turn before one repeats.",
    ),
    Number(
        "GlitchFrom", "Time between them, from",
        "The shortest time from one glitch to the next, for each robot. Higher = rarer.", 1, 300, 1, "s",
    ),
    Number("GlitchTo", "Time between them, to", "The longest time from one glitch to the next.", 1, 300, 1, "s"),
    Switch("GlitchSlips", "Slipping picture", "Bands of the picture jump to the sides."),
    Switch("GlitchRolls", "Rolling picture", "The whole picture runs up or down and is squashed."),
    Switch("GlitchLights", "Dropping light", "The light behind the picture drops a few times in a row."),
    Number(
        "ScreenGlitchStrength", "Strength",
        "How bad a glitch is. For slipping pictures this also applies to hits and damage.", 20, 200, 10, "%",
    ),
    Number(
        "ScreenGlitchLength", "Length",
        "How long a glitch takes. For slipping pictures this also applies to hits and damage.", 50, 300, 10, "%",
    ),
    Heading("Other effects"),
    Number(
        "CrackleVolume", "Crackle volume",
        "The crackle of the screens, including the original game's own. 0 = silent.", 0, 200, 10, "%",
    ),
    Number(
        "BrokenGlitches", "Broken Securitrons",
        "Old World Blues: how badly their pictures slip all the time. 0 = they hold still.", 0, 200, 10, "%",
    ),
    Switch(
        "HitRolls", "Roll on head hits",
        "The picture goes dark, rolls and is stretched when a robot is hit on the head, as in the original.",
    ),
    Switch("GlassShine", "Reflection on the glass", "On all the screens, as in the original. Off: clear glass."),
    Number(
        "CrtGlass", "Curved CRT glass",
        "The robots' screens look like an old television's thick, curved glass, darker at the edge. "
        "0 = flat, as in the original.",
        0, 200, 10, "%",
    ),
    Switch(
        "GlassFollows", "Glass moves with you",
        "On the closest robot and the big screens, the light and shade of the curved glass change as you walk "
        "around it.",
    ),
    Switch(
        "OriginalGlitches", "The original's own glitches too",
        "Rolling and flickering every few seconds, all robots at once, as in the original game.",
    ),
))

FIGHTS_AND_DAMAGE = Page("Fights and damage", (
    Heading("Red alert"),
    Switch("RedAlert", "Red screens in a fight", "The robots' screens turn red while they fight."),
    Switch(
        "RedAlertTear", "Tearing picture",
        "The picture tears for a moment while it turns red, or grey again. Off: it just changes.",
    ),
    Heading("Hits"),
    Switch("HitFlinch", "Flinching", "They squeeze their eyes shut and jerk when they are hit."),
    Switch(
        "HeavyHits", "Glitch on heavy hits", "The picture slips badly when one hit takes a lot of a robot's life.",
    ),
    Number("HeavyHitPercent", "A heavy hit takes", "This much of a robot's life at once, or more.", 5, 100, 5, "%"),
    Switch(
        "LowHealth", "Glitches when badly damaged", "The picture slips again and again when little life is left.",
    ),
    Number("LowHealthPercent", "Badly damaged below", "This much of a robot's life.", 5, 95, 5, "%"),
    Heading("Death and new faces"),
    Switch(
        "DeathScreen", "Screen goes off at death",
        "They wince, then the screen goes off like an old television. Off: as in the original, a flash and it's gone.",
    ),
    Switch(
        "Reboot", "Snow when a robot changes",
        "While a police robot becomes a soldier, or Victor turns up on another robot.",
    ),
    Number(
        "RebootSeconds", "Snow lasts",
        "For a police robot that becomes a soldier. When Victor turns up it's always short.", 1, 8, 1, "s",
    ),
))

PENTHOUSE = Page("Penthouse", (
    Heading("The big screen"),
    Switch(
        "BigScreenRolls", "Rolling picture",
        "Mr. House's or Yes Man's picture rolls now and then, as in the original.",
    ),
    Number(
        "BigScreenRollEvery", "Time between rolls",
        "The shortest time. 0 = as in the original: every 20 s, and once a minute while he talks.", 0, 600, 5, "s",
    ),
    Number(
        "BigScreenFlicker", "Flickering light",
        "The light of the big screen changes by a few percent all the time. 100 = as in the original, 0 = steady.",
        0, 400, 20, "%",
    ),
    Number(
        "BigScreenGlass", "Curved CRT glass",
        "The big screens look like an old television's thick, curved glass, darker at the edge. "
        "0 = flat, as in the original.",
        0, 200, 10, "%",
    ),
    Switch(
        "JumpGlitches", "Glitch at a jump",
        "When you skip one of Mr. House's lines or interrupt him while he waits, a short glitch hides the jump to the "
        "next video.",
    ),
    Number(
        "JumpGlitchFrom", "Only for jumps bigger than",
        "When he is interrupted while he waits. 0 = always, 100 = usual, more = only big jumps. "
        "A skipped line always has a glitch.",
        0, 300, 10, "%",
    ),
    Switch(
        "BigScreenLine", "Light line", "The bright line that runs down over the picture, as in the original.",
    ),
    Heading("Security cameras"),
    Switch(
        "PenthouseCameras", "Live cameras",
        "The small screens beside the big one show moving cameras. Off: the game's own still pictures.",
    ),
    Switch("CameraPan", "Cameras turn", "They pan slowly from side to side."),
    Number("CameraNoise", "Grain and flicker", "0 = clean pictures.", 0, 200, 10, "%"),
    Number(
        "CameraSwitchEvery", "Time until another camera", "On average. 0 = each screen keeps its camera.",
        0, 120, 1, "s",
    ),
    Number(
        "CameraLostEvery", "Time until one fails",
        "One of them shows only snow for a moment. On average. 0 = never.", 0, 300, 5, "s",
    ),
))

ROBOTS_AND_SOUND = Page("Robots and sound", (
    Heading("Robots"),
    Switch("EyesFollow", "Eyes follow you", "They look at you, and their eyes go along when their body turns."),
    Switch(
        "Suspicious", "Suspicious look",
        "They narrow their eyes and scan around when something has alerted them.",
    ),
    Switch("Smoke", "Smoke and steam", "From Victor's cigarette, the soldiers' cigars and Muggy's cup."),
    Heading("Siren"),
    Switch(
        "Siren", "Police siren",
        "The police and army robots chirp when something alerts them and when a fight begins.",
    ),
    Number("SirenVolume", "Siren volume", "The game's own effects volume applies too.", 0, 200, 10, "%"),
    Choice(
        "SirenSounds", "Which siren",
        "The game's own eight sounds. The original uses three of them, in its intro film.",
        (
            "Siren 1 (intro film)", "Siren 2 (intro film)", "Siren 3", "Siren 4", "Siren 5",
            "Siren 6 (intro film, usual)", "Siren 7", "Siren 8",
        ),
        "In the file it can be several numbers in a row, as in `67`: one of them is picked each time.",
    ),
    Heading("Voices"),
    Switch(
        "VictorAllLines", "All of Victor's fight lines",
        "In the original most of them never play. YUP fixes that too. Switching it off takes effect at the next start.",
    ),
))

PAGES = (FACES, SCREEN_EFFECTS, FIGHTS_AND_DAMAGE, PENTHOUSE, ROBOTS_AND_SOUND)

FILE_SETTINGS = (
    FileSetting("ClipDir", "The folder of Mr. House's videos for his big screen in the Lucky 38."),
    FileSetting("DamClipDir", "The folder of the videos for his robot at Hoover Dam."),
    FileSetting(
        "ElijahFountainClipDir",
        "The folder of the videos of Father Elijah at the fountain in Dead Money. There are none yet.",
    ),
    FileSetting(
        "ElijahVaultClipDir",
        "The folder of the videos of Father Elijah in the vault in Dead Money. There are none yet.",
    ),
    FileSetting(
        "DamScreensClipDir", "The folder of Mr. House's videos for the screens in the power plant of Hoover Dam.",
    ),
    FileSetting("AudioDir", "A folder of voice files (.wav), played along when PlayKey starts a video.", True),
    FileSetting("TextureName", "The texture that Mr. House's videos replace on his big screen."),
    FileSetting(
        "PlayKey", "The key that plays Mr. House's next speech, as a decimal virtual-key code. 0 = none.", True,
    ),
    FileSetting("StopKey", "The key that stops it.", True),
)


def all_settings() -> list[Setting]:
    """Every setting of the menu, in its order."""
    return [setting for page in PAGES for setting in page.settings()]


def _page_problems(page: Page) -> Iterator[str]:
    """What the Mod Configuration Menu couldn't show properly."""
    if len(page.lines) > LINES_PER_PAGE:
        yield f"page {page.title}: more than {LINES_PER_PAGE} lines"
    if page.columns == 2:
        if len(page.lines) % 2 or any(isinstance(line, Heading) for line in page.lines):
            yield f"page {page.title}: two columns need pairs of settings, without headings"
    elif len({line.title for line in page.lines}) < len(page.lines):
        yield f"page {page.title}: two lines have the same title"


def check(values: Mapping[str, str]) -> None:
    """Raises a ValueError unless the table and the values of ScreenPresence.ini have the same keys and fit together."""
    settings = all_settings()
    keys = [setting.key for setting in settings] + [setting.key for setting in FILE_SETTINGS]
    problems = [f"{key} is in the table twice" for key in sorted({key for key in keys if keys.count(key) > 1})]
    problems += [f"{key} is not in ScreenPresence.ini" for key in keys if key not in values]
    problems += [f"{key} is not in the table of settings" for key in values if key not in keys]
    for page in PAGES:
        problems += _page_problems(page)
    for setting in settings:
        if setting.key in values:
            problem = setting.problem(int(values[setting.key]))
            if problem:
                problems.append(f"{setting.key}: {problem}")
    if problems:
        raise ValueError("The settings don't fit together:\n  " + "\n  ".join(problems))
