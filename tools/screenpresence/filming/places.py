# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The robots, where they stand while they are filmed, and how the player gets there.

A place knows two scripts: travel() takes the player there, and people() puts everybody where they belong once the place
is loaded. Positions, form ids and names are those of the game's data; the comments give the game's own names.
"""
from __future__ import annotations

from abc import ABC, abstractmethod
from dataclasses import dataclass

from .cameras import Point, Screen, ahead
from .script_lines import GameForm, declare, set_form, stand_at, stand_still, switch_off

NEW_VEGAS = "FalloutNV.esm"
OLD_WORLD_BLUES = "OldWorldBlues.esm"

VOICES = "Data\\Sound\\Voice\\"
SECURITRON_VOICE = VOICES + NEW_VEGAS + "\\RobotVictor\\"       # Victor, the police and the army
YES_MAN_VOICE = VOICES + NEW_VEGAS + "\\RobotYesMan\\"
JANE_VOICE = VOICES + NEW_VEGAS + "\\FemaleAdult05\\"
HOUSE_VOICE = VOICES + NEW_VEGAS + "\\CreatureUniqueMrHouse\\"
MUGGY_VOICE = VOICES + OLD_WORLD_BLUES + "\\NVDLC03MuggyVoiceSinkMale\\"

PLAYER = GameForm("00000014")
CLEAR_AND_WINDY = GameForm("0011E6E2")                          # NVWastelandClearWindy


@dataclass(frozen=True, kw_only=True)
class Place(ABC):
    """Somewhere in the game where something is filmed."""

    arrival: Point                                              # the player is there when they are close to this
    switched_off: tuple[GameForm, ...] = ()                     # things that spoil the picture

    @abstractmethod
    def travel(self, hour: float | None) -> list[str]:
        """Takes the player there, at this time of the day."""

    @abstractmethod
    def people(self) -> list[str]:
        """Puts everybody in place."""

    @abstractmethod
    def speaker(self) -> GameForm:
        """Whose voice is heard."""

    def set_up(self) -> list[str]:
        """Everybody in place, and out of the picture what doesn't belong there."""
        return self.people() + switch_off(self.switched_off)


def set_hour(hour: float | None) -> list[str]:
    """Sets the clock, if it matters."""
    return [f"set gamehour to {hour}"] if hour else []


@dataclass(frozen=True, kw_only=True)
class RobotPlace(Place):
    """A robot that is somewhere already: the player goes to it."""

    robot: GameForm
    screen: Screen

    def travel(self, hour: float | None) -> list[str]:
        """To a place in front of the robot."""
        position = self.screen.position
        front = ahead(position, self.screen.heading, 90)
        lines = declare("rWho") + [set_form("rWho", self.robot)] + set_hour(hour)
        return lines + ["rWho.Enable", f"Player.MoveTo rWho {front.x - position.x:.0f} {front.y - position.y:.0f} 5"]

    def people(self) -> list[str]:
        """The robot stays where it is."""
        lines = declare("rWho") + [set_form("rWho", self.robot)]
        return lines + stand_at("rWho", self.screen.position, self.screen.heading)

    def speaker(self) -> GameForm:
        """The robot itself."""
        return self.robot


def robot_place(robot: GameForm, screen: Screen, switched_off: tuple[GameForm, ...] = ()) -> RobotPlace:
    """The place where a robot is."""
    return RobotPlace(arrival=screen.position, robot=robot, screen=screen, switched_off=switched_off)


@dataclass(frozen=True, kw_only=True)
class Goodsprings(RobotPlace):
    """Victor in Goodsprings: he and the player go to one of the game's markers, in weather that is always the same."""

    marker: GameForm
    player_offset: str                                          # from the marker: x, y, z

    def travel(self, hour: float | None) -> list[str]:
        """To the marker. If something has killed him, he is alive again."""
        lines = declare("rWho", "rMark", "rSky")
        lines += [set_form("rWho", self.robot), set_form("rMark", self.marker), set_form("rSky", CLEAR_AND_WINDY)]
        lines += set_hour(hour)
        lines += ["if rWho.GetDead", "\trWho.ResurrectActor 1", "endif", "rWho.Enable", "rWho.MoveTo rMark"]
        return lines + ["ForceWeather rSky 1", f"Player.MoveTo rMark {self.player_offset}"]


@dataclass(frozen=True, kw_only=True)
class LegatesCamp(Place):
    """The Legate's camp at Hoover Dam: four soldiers of the Securitron army in front of General Oliver.

    In a script they are rA (at the front) to rD, and rGeneral. The game has the General look away from them: he is
    turned round. The Legion's people and dogs, who are there before the battle, are switched off.
    """

    soldiers: tuple[GameForm, GameForm, GameForm, GameForm]     # the first is the front one, who speaks
    soldiers_marker: GameForm                                   # switches the other three on
    general: GameForm
    legion: tuple[GameForm, ...]
    front_soldier: Screen
    general_position: Point
    general_heading: float

    def declarations(self) -> list[str]:
        """The names of everybody, for a script about them."""
        names = ("rA", "rB", "rC", "rD", "rGeneral")
        forms = (*self.soldiers, self.general)
        return declare(*names, "rOther") + [set_form(name, form) for name, form in zip(names, forms)]

    def travel(self, hour: float | None) -> list[str]:
        """To the General."""
        lines = self.declarations() + set_hour(hour)
        for form in (self.soldiers_marker, self.soldiers[0]):
            lines += [set_form("rOther", form), "rOther.Enable"]
        for form in self.legion:
            lines += [set_form("rOther", form), "rOther.Disable"]
        return lines + ["rGeneral.Enable", "Player.MoveTo rGeneral 120 40 20"]

    def people(self) -> list[str]:
        """The soldiers with calm faces, the front one and the General face to face."""
        lines = self.declarations()
        lines += [f"SetSecuritronExpression r{letter} Infantry Neutral" for letter in "ABCD"]
        lines += stand_at("rA", self.front_soldier.position, self.front_soldier.heading)
        lines += stand_at("rGeneral", self.general_position, self.general_heading)
        for letter in "BCD":
            lines += stand_still(f"r{letter}")
        return lines

    def speaker(self) -> GameForm:
        """The front soldier."""
        return self.soldiers[0]


@dataclass(frozen=True, kw_only=True)
class Penthouse(Place):
    """In front of Mr. House's screen in the Lucky 38."""

    screen: Screen
    marker: GameForm                                            # the game itself uses it for conversations with him

    def travel(self, hour: float | None) -> list[str]:
        """To the marker."""
        return declare("rMark") + [set_form("rMark", self.marker)] + set_hour(hour) + ["Player.MoveTo rMark"]

    def people(self) -> list[str]:
        """There is nobody to put in place."""
        return []

    def speaker(self) -> GameForm:
        """The player: so he is as loud from far back as from close by. His video doesn't ask who speaks."""
        return PLAYER


# ---------------------------------------------------------------- where they are

VICTOR = GameForm("001073E8")                                   # GSVictorRef
VICTOR_SCALE = 0.9
VICTOR_AT_DOCS_ROAD = Screen(Point(-72098, -310, 8219), 0, VICTOR_SCALE)        # where his round begins
VICTOR_AT_HIS_SHACK = Screen(Point(-72320, -6000, 8320), 0, VICTOR_SCALE)       # where he usually is

DOC_MITCHELLS_HOUSE = Goodsprings(
    arrival=Point(-72500, 500, 8300), robot=VICTOR, screen=VICTOR_AT_DOCS_ROAD,
    marker=GameForm("0016ADC5"), player_offset="0 900 200",     # GSVictorCircuitStartMarkerREF
)
VICTORS_SHACK = Goodsprings(
    arrival=VICTOR_AT_HIS_SHACK.position, robot=VICTOR, screen=VICTOR_AT_HIS_SHACK,
    marker=GameForm("00154154"), player_offset="0 260 5",       # VES01VictorGSHomeBase
)
STRIP = robot_place(GameForm("0013BB1F"), Screen(Point(-112, 3408, 1024), 235))         # VStreetBot04REF
BENNYS_WORKSHOP = robot_place(GameForm("001164FA"), Screen(Point(820, 1090, 7232), 121))        # VMQTopsYesManREF
JANES_CORNER = robot_place(                                     # Lucky38JaneREF; without the bright red lamp behind her
    GameForm("00116A52"), Screen(Point(-2476, 5772, 19195), 33, 0.88), (GameForm("0012A5D5", NEW_VEGAS),)
)
SINK = robot_place(GameForm("E6F8", OLD_WORLD_BLUES), Screen(Point(1565, -815, 0), 303, 0.3))   # NVDLC03MuggyREF

CAMP = LegatesCamp(
    arrival=Point(103040, 18736, 5356),
    soldiers=(                                                  # LegateCampSecuritron02REF, 04, 01, 03
        GameForm("00155DC3"), GameForm("00155DC1"), GameForm("00155DC2"), GameForm("00155DC4")
    ),
    soldiers_marker=GameForm("00155DC9"),                       # VHDLegateCampSecuritronMarker
    general=GameForm("001483F1"),                               # vHDGeneralOliverRef2
    legion=(                                                    # three Praetorians, and the marker of the dogs
        GameForm("00143E25"), GameForm("00143E21"), GameForm("00143E20"), GameForm("0014E9D9")
    ),
    front_soldier=Screen(Point(102725, 18743, 5361), 97),
    general_position=Point(103040, 18736, 5356),
    general_heading=277,
)

HOUSE_SCREEN = Screen(Point(-1039.4, 5335.3, 18948.8), 315.0, forward=10.0, height=203.0)       # 250 wide, 160 high
RED_LAMPS = tuple(GameForm(form_id, NEW_VEGAS) for form_id in ("0012A5D3", "0012A5D4", "0012A5D5"))
HOUSE_MARKER = GameForm("00156BDE")                             # VHouseEndGameMarker


def penthouse(arrival: Point) -> Penthouse:
    """Mr. House's room, for a camera that starts there. The bright red lamps are off."""
    return Penthouse(arrival=arrival, screen=HOUSE_SCREEN, marker=HOUSE_MARKER, switched_off=RED_LAMPS)


PENTHOUSE_ELEVATOR = penthouse(Point(-1800, 5700, 19050))
PENTHOUSE_SCREEN = penthouse(Point(-1500, 5700, 19050))
