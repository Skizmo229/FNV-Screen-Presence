// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Which lines are shown in the list: a tab, what was searched for, and one of the filters.

import { hasNote, verdictOf } from "./notes.js";
import { state } from "./state.js";

/** The filters: [name, title, test]. */
export const FILTERS = [
    ["all", "All", () => true],
    ["new", "New", line => line.news === "new"],
    ["changed", "Other pictures", line => line.news === "changed"],
    ["todo", "To judge", line => !verdictOf(line)],
    ["good", "Right", line => verdictOf(line) === "good"],
    ["minor", "Small flaw", line => verdictOf(line) === "minor"],
    ["fix", "Needs a fix", line => verdictOf(line) === "fix"],
    ["noted", "Has a note", hasNote],
    ["answered", "Answered", line => !!line.answer],
    ["pairs", "Two versions", line => !!line.pair],
    ["game", "In the game", line => !!line.in_game],
];

/** Whether a line is in the open tab, or fits what was searched for. */
export function isFound(line) {
    const query = state.query.trim().toLowerCase();
    if (!query) return line.tab === state.tab;
    if (/^#?\d+$/.test(query)) return line.number === Number(query.replace("#", ""));
    const marks = line.lane.map(([, name]) => name);
    return [line.text, line.cue, line.id, ...marks].join(" ").toLowerCase().includes(query)
        || hasNote(line, query);
}

/** The lines in the list, in their order. */
export function shownLines() {
    const test = FILTERS.find(([name]) => name === state.filter)[2];
    return state.lines.filter(line => isFound(line) && test(line));
}

/** The line so many places further in the list. One that has just left it is followed by its nearest neighbour. */
export function lineFurther(by) {
    const lines = shownLines();
    const place = lines.indexOf(state.line);
    if (place >= 0) return lines[place + by];
    if (by > 0) return lines.find(line => line.number > state.line.number);
    return lines.filter(line => line.number < state.line.number).pop();
}
