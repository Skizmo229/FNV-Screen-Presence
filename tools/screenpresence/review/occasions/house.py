# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""When Mr. House says his lines: the tabs of his page, and which speeches belong to each.

Most of a conversation lies together in the automatic pieces (house/speeches.py), so most tabs are lists of those. The
missions are sorted speech by speech. Speeches are numbered as in data/house: by their place in the cut list.
"""
from __future__ import annotations

from ..page_data import Accent, Page, Tab

WHO = "house"
WAITING_TAB, DAM_TAB, PANELS_TAB = "idle", "dam", "panels"

TABS = (
    Tab("fort", "At the Fort"),
    Tab("meet", "First meeting"),
    Tab("back", "Coming back to him"),
    Tab("fled", "Benny got away"),
    Tab("who", "Who he is"),
    Tab("job", "Benny and the job"),
    Tab("vegas", "Vegas and the NCR"),
    Tab("keep", "Keeping the Chip"),
    Tab("chip", "Handing over the Chip"),
    Tab("demo", "The basement demo"),
    Tab("sent", "Sent to the Fort"),
    Tab("bunker", "In the bunker"),
    Tab("boomers", "The Boomers"),
    Tab("omertas", "The Omertas"),
    Tab("steel", "The Brotherhood"),
    Tab("kimball", "President Kimball"),
    Tab("battle", "The battle to come"),
    Tab("between", "Between missions"),
    Tab("before", "Old Vegas"),
    Tab(PANELS_TAB, "Power plant"),
    Tab(DAM_TAB, "After the battle"),
    Tab(WAITING_TAB, "The long wait"),
)

PIECES_OF_TAB = {
    "fort": "g01 g02 g03",
    "meet": "g05 g16 g17 g18",
    "back": "g04 g06 g07 g08",
    "who": "g19 g20",
    "job": "g21 g28 g29 g30 g31 g32 g33 g34 g35 g36 g48",
    "vegas": "g22 g23 g24 g25 g26 g27",
    "keep": "g43 g44",
    "chip": "g40 g41 g42 g45",
    "demo": "g80 g81 g82",
    "sent": "g37 g38 g39",
    "bunker": "g52 g53 g54 g55 g56 g57 g58",
}
SPEECHES_OF_TAB = {         # they come before the pieces
    "meet": "315 316 317 318",
    "boomers": "38 39 40 41 66 171 172 173 194 197 257 258",
    "omertas": "42 43 44 45 46 67 174 175 176 182 183 185 186 255 256 285 286 287 288 289 290 291 292 296",
    "steel": "47 48 49 68 169 170 181 189 190 191 192 231 232 253 254 283 284",
    "kimball": "50 51 52 53 54 55 56 57 69 162 163 164 165 166 188 250 251 252 260 261 262 263 264 275 276 277 278 279 "
               "280 282",
    "battle": "58 59 60 61 168 198 245 246 247 248 249 265 266 267 268 269 270 271 272 273 274 297 345 346 352 353",
    "between": "62 63 167 184 187 193 195 196 233 259 281 293 294 295 341 342 343 344 347 348 349",
    "who": "350 351",
}
GROUPED_PIECES_OF_TAB = {"fled": "h29 h30 h31"}     # pieces put together by hand that are about one thing
LINES_OF_TAB = {            # single lines that belong somewhere else than the piece they are in
    "sent": "1228a0_1 127169_1 127169_2 12716a_1",
    "before": "14eace_1 14eace_2 14eacf_1 14eacf_2 14eacf_3 14ead0_1 14ead0_2 14ead0_3 14ead0_4 14ead1_1 14ead1_2 "
              "14ead1_3 14ead1_4 1558d9_1 1558d9_2 1558d9_3",
}


def _tab_by_member(members_of_tab: dict[str, str]) -> dict[str, str]:
    """{member: its tab} from {tab: "member member ..."}."""
    return {member: tab for tab, members in members_of_tab.items() for member in members.split()}


_BY_LINE = _tab_by_member(LINES_OF_TAB)
_BY_GROUPED_PIECE = _tab_by_member(GROUPED_PIECES_OF_TAB)
_BY_SPEECH = _tab_by_member(SPEECHES_OF_TAB)
_BY_PIECE = _tab_by_member(PIECES_OF_TAB)


def tab_of(line_id: str, video_piece: str, speech: int, packed_piece: str) -> str:
    """The tab of a line of the big screen.

    video_piece: the piece that its video was made of. packed_piece: the automatic one that it is in too.
    """
    return (
        _BY_LINE.get(line_id)
        or _BY_GROUPED_PIECE.get(video_piece)
        or _BY_SPEECH.get(str(speech))
        or _BY_PIECE[packed_piece]
    )


HOUSE_PAGE = Page(
    who=WHO,
    title="Mr. House",
    accent=Accent("#6f4c00", "#ffffff", "#e3b94f", "#1d1503"),
    tabs=TABS,
    step_s=0.04,            # one picture of his videos
    picture_ratio="8 / 5",
    lane_hint="What the video generator was asked for. Click to go to a moment.",
    moods=(
        "calm", "amused", "smug", "proud", "warm", "wistful", "eager", "persuasive", "impatient", "cold", "stern",
        "holding back anger", "grave", "disappointed", "surprised",
    ),
    flaws=(
        "lips off", "eyes shut too long", "stares", "too stiff", "moves too much", "hands or arms", "face looks odd",
        "picture jumps",
    ),
)
