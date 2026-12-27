# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The script: every recorded line of Mr. House, what it says, who shows it, and what follows it.

It joins the voice files in the game's archives to the dialogue records in its plugin file, and writes one row for each
file. The script holds text of the game, so it stays in the workspace. The same is done for Father Elijah of Dead Money,
who is on two screens of his own.
"""
from __future__ import annotations

from collections import Counter
from collections.abc import Callable, Sequence
from concurrent.futures import ThreadPoolExecutor
from dataclasses import asdict, dataclass, fields
from pathlib import Path

from .. import config
from ..ffmpeg import run_ffmpeg
from ..fnv import dialogue
from . import folders
from .tables import read_table, write_table

IN_GAME = "in game"
NO_RECORD = "cut: no dialogue record"
NO_RESPONSE = "cut: response number not in record"

PLAYER_CHOICE = "player choice"             # what follows a speech
CONVERSATION_ENDS = "conversation ends"
HE_CONTINUES = "House continues"            # another record of his plays next; the player isn't asked
SCENE = "scene"                             # a scripted conversation; the player isn't asked

PENTHOUSE_SCREEN = "penthouse screen"       # who shows a line
DAM_ROBOT_SCREEN = "Hoover Dam securitron screen"
POWER_PLANT_SCREEN = "check: spoken at Hoover Dam"
FOUNTAIN_HOLOGRAM = "fountain hologram"
VAULT_SCREEN = "vault screen"
NO_SCREEN = "none: "

SILENCE_AFTER_WAV_S = 0.5
MAX_JOBS = 8


@dataclass(frozen=True)
class ScriptLine:
    """One recorded line. The names of the fields are the columns of the table."""

    line_id: str                    # form id of the dialogue record, number of the response
    voice_file: str
    duration_s: float
    video_target: str               # who shows it
    quest: str
    quest_name: str
    topic: str
    topic_type: str
    player_prompt: str
    house_line: str
    after_speech: str
    directions: str                 # the writers' stage directions
    emotion: str
    emotion_value: int | None
    speaker: str
    status: str
    script_notes: str
    video_status: str = ""          # for notes by hand

    @property
    def clip_name(self) -> str:
        """What the line's clip is called: as its voice file, without the ending."""
        return Path(self.voice_file).stem

    @property
    def record(self) -> str:
        """The dialogue record it belongs to: the lines of a speech have the same one."""
        return self.line_id.split("_")[0]


@dataclass(frozen=True)
class Voice:
    """Somebody whose lines are collected."""

    source: dialogue.VoiceSource
    script: str                                     # the table, below the workspace's folder of videos
    target: Callable[[str, str, str], str]          # who shows a line, by its quest, speaker and topic
    only_on_screens: bool = False                   # leave out the lines that no screen shows


def _house_target(quest: str, speaker: str, _topic: str) -> str:
    """MrHouse is the creature behind the penthouse's screen, NVCRMrHouse his body in the life support pod."""
    if "VHDSecuritronHouse" in speaker:
        return DAM_ROBOT_SCREEN
    if speaker == "NVCRMrHouse":
        return NO_SCREEN + "his body in the pod"
    if quest == "VHDHouseBattle":
        return POWER_PLANT_SCREEN
    return PENTHOUSE_SCREEN


def _dam_target(_quest: str, speaker: str, _topic: str) -> str:
    """His robot at Hoover Dam has its recordings among those of the other robots."""
    return DAM_ROBOT_SCREEN if "VHDSecuritronHouse" in speaker else NO_SCREEN + "another robot"


def _elijah_target(quest: str, speaker: str, topic: str) -> str:
    """Elijah is a hologram at the fountain, and on the vault's screen while he talks over its intercom."""
    if "NVDLC01ElijahTalkingActivator" in speaker or "NVDLC01PSElijahIntercom" in speaker:
        return FOUNTAIN_HOLOGRAM
    if quest == "NVDLC01ElijahDialogue" and topic.startswith("NVDLC01ElijahDialogueNVDLC01Elijah"):
        return VAULT_SCREEN
    return NO_SCREEN + "only heard, or he is there himself"


_BASE_GAME = ("Fallout - Voices1.bsa", "Update.bsa")
VOICES = {
    "house": Voice(
        dialogue.VoiceSource("falloutnv.esm\\creatureuniquemrhouse", _BASE_GAME, "FalloutNV.esm"),
        "house_dialogue.csv",
        _house_target,
    ),
    "dam": Voice(
        dialogue.VoiceSource("falloutnv.esm\\robotvictor", _BASE_GAME, "FalloutNV.esm"),
        "dam/dam_dialogue.csv",
        _dam_target,
        only_on_screens=True,
    ),
    "elijah": Voice(
        dialogue.VoiceSource("deadmoney.esm\\nvdlc01maleuniqueelijah", ("DeadMoney - Main.bsa",), "DeadMoney.esm"),
        "elijah/elijah_dialogue.csv",
        _elijah_target,
    ),
}


def after_speech(info: dialogue.Info, topic: dialogue.Topic | None) -> str:
    """What happens once the last response of this record has been said."""
    if info.goodbye:
        return CONVERSATION_ENDS
    if info.followups:
        return HE_CONTINUES
    if info.choices or (topic and topic.type_name == "Topic"):
        return PLAYER_CHOICE        # without choices of its own, the list of topics comes back
    return SCENE


def _sort_key(
    voice_file: dialogue.VoiceFile, info: dialogue.Info | None, lines: dialogue.Dialogue
) -> tuple[bool, str, int, int, int, int]:
    """The order of the conversations: by quest, topic and record. What has no record comes last.

    The game says the responses of a record in the record's order, which isn't always that of their numbers.
    """
    last = 1 << 30
    if info is None:
        return True, "~", last, 0, 99, voice_file.response
    topic = lines.topics.get(info.topic)
    quest = lines.quests.get(info.quest)
    in_record = voice_file.response in info.responses
    return (
        not in_record,
        quest.editor_id if quest else "~",
        topic.order if topic else last,
        info.order,
        list(info.responses).index(voice_file.response) if in_record else 99,
        voice_file.response,
    )


def _script_line(
    voice: Voice, voice_file: dialogue.VoiceFile, lines: dialogue.Dialogue, forms: dict[int, dialogue.Form]
) -> ScriptLine:
    """The row for one voice file."""
    info = lines.infos.get(voice_file.formid)
    response = info.responses.get(voice_file.response) if info else None
    topic = lines.topics.get(info.topic) if info else None
    quest = lines.quests.get(info.quest) if info else None
    speaker = "; ".join(sorted(dialogue.name_of(form, forms) for form in dialogue.speakers_of(info))) if info else ""
    text, directions = dialogue.split_directions(response.text) if response else ("", "")
    quest_id = quest.editor_id if quest else ""
    topic_id = topic.editor_id if topic else ""
    prompt = (info.prompt or (topic.text if topic else "")) if info else ""
    return ScriptLine(
        line_id=f"{voice_file.formid:08X}_{voice_file.response}",
        voice_file=voice_file.file,
        duration_s=round(voice_file.seconds, 2),
        video_target=voice.target(quest_id, speaker, topic_id),
        quest=quest_id,
        quest_name=quest.name if quest else "",
        topic=topic_id,
        topic_type=topic.type_name if topic else "",
        player_prompt=prompt,
        house_line=text,
        after_speech=after_speech(info, topic) if info else "",
        directions=directions,
        emotion=response.emotion if response else "",
        emotion_value=response.emotion_value if response else None,
        speaker=speaker,
        status=IN_GAME if response else NO_RESPONSE if info else NO_RECORD,
        script_notes=response.notes if response else "",
    )


def make_script(name: str, voice_files: Sequence[dialogue.VoiceFile]) -> list[ScriptLine]:
    """The script of one of VOICES, from the game's files, in the order of the conversations."""
    voice = VOICES[name]
    plugin = memoryview((config.game_data() / voice.source.plugin).read_bytes())
    lines = dialogue.read_dialogue(plugin, {file.formid for file in voice_files})
    speakers: set[int] = set()
    for info in lines.infos.values():
        speakers |= dialogue.speakers_of(info)
    forms = dialogue.resolve_forms(plugin, speakers)
    in_order = sorted(voice_files, key=lambda file: _sort_key(file, lines.infos.get(file.formid), lines))
    script = [_script_line(voice, file, lines, forms) for file in in_order]
    if voice.only_on_screens:
        script = [line for line in script if not line.video_target.startswith(NO_SCREEN)]
    return script


def write_script(path: Path, script: Sequence[ScriptLine]) -> None:
    """Writes the table."""
    path.parent.mkdir(parents=True, exist_ok=True)
    write_table(path, [asdict(line) for line in script])


def read_script(name: str) -> list[ScriptLine]:
    """The script of one of VOICES, as write_script() left it in the workspace."""
    path = folders.videos() / VOICES[name].script
    if not path.exists():
        raise SystemExit(f"{path} is missing: python tools/sp.py house script {name}")
    script = []
    for row in read_table(path):
        values: dict[str, object] = {field.name: row[field.name] for field in fields(ScriptLine)}
        values["duration_s"] = float(row["duration_s"])
        values["emotion_value"] = int(row["emotion_value"]) if row["emotion_value"] else None
        script.append(ScriptLine(**values))
    return script


def write_recordings(voice_files: Sequence[dialogue.VoiceFile], folder: Path) -> None:
    """Every line as a WAV file with half a second of silence behind it."""
    folder.mkdir(parents=True, exist_ok=True)

    def write(voice_file: dialogue.VoiceFile) -> None:
        """Writes one of them."""
        target = folder / (Path(voice_file.file).stem + ".wav")
        run_ffmpeg(["-i", "pipe:0", "-af", f"apad=pad_dur={SILENCE_AFTER_WAV_S}", target], voice_file.ogg)

    with ThreadPoolExecutor(MAX_JOBS) as pool:
        list(pool.map(write, voice_files))


def write_order(script: Sequence[ScriptLine], path: Path) -> None:
    """_order.txt for the plugin: a line for every speech, with its clips in the order in which the game says them.

    Each is written as name:seconds, with the length of the voice.
    """
    speeches: dict[str, list[str]] = {}
    for line in script:
        if line.status == IN_GAME:
            speeches.setdefault(line.record, []).append(f"{line.clip_name}:{line.duration_s}")
    with open(path, "w", encoding="utf-8", newline="\n") as file:
        file.writelines(" ".join(speech) + "\n" for speech in speeches.values())


def _print_totals(title: str, script: Sequence[ScriptLine], key: Callable[[ScriptLine], str]) -> None:
    """How many lines and minutes there are of each kind."""
    count: Counter[str] = Counter()
    seconds: Counter[str] = Counter()
    for line in script:
        count[key(line)] += 1
        seconds[key(line)] += line.duration_s
    print(f"\n{title}:")
    for name, lines in count.most_common():
        print(f"  {lines:4}  {seconds[name] / 60:5.1f} min  {name or '(none)'}")


def run(name: str, with_recordings: bool, target: Path | None = None) -> None:
    """The step "script": writes the table of one of VOICES, and says what is in it."""
    voice_files = dialogue.voice_files(config.game_data(), VOICES[name].source)
    script = make_script(name, voice_files)
    path = target or folders.videos() / VOICES[name].script
    write_script(path, script)
    print(f"{len(script)} lines in {path}")
    _print_totals("shown by", script, lambda line: line.video_target)
    _print_totals("said by", script, lambda line: line.speaker)
    _print_totals("quests", script, lambda line: line.quest)
    _print_totals("in the game or not", script, lambda line: line.status)
    if with_recordings:
        folder = folders.videos() / "audio"
        write_recordings(voice_files, folder)
        print(f"\n{len(voice_files)} recordings in {folder}")
