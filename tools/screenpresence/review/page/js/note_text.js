// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// How a place in a line is written in a note, and how wishes for it are put in and taken out again.
//
// A row of a note begins with its place: "Whole line: ", "2.4s "partner": " or "1.2-2.6s "you look like": ". Behind it
// stands what somebody wrote, or a mood or flaw that was picked. Nothing here touches the page, so it can be tested.

const WHOLE_LINE = "Whole line: ";

const NEARLY_S = 0.03;              // a word counts as said a little before it starts
const VOICE_IS_OVER_S = 0.1;        // after its end
const LINE_HAS_STARTED_S = 0.05;
const MOST_WORDS = 7;               // more are shortened
const SHOWN_AT_EACH_END = 3;

/** A word without the punctuation around it. */
function bareWord(word) {
    return word.replace(/^[^\w]+|[^\w]+$/g, "");
}

/** The place of the word that is said at a moment; -1 before the first. */
export function wordAt(line, seconds) {
    let place = -1;
    line.words.forEach(([start], index) => { if (start <= seconds + NEARLY_S) place = index; });
    return place;
}

/** Whether the voice is over at a moment. */
export function isAfterVoice(line, seconds) {
    return seconds > line.voice_ends_s + VOICE_IS_OVER_S;
}

/** Whether he waits for an answer at a moment. */
function isWaiting(line, seconds) {
    return line.waits_from_s != null && isAfterVoice(line, seconds);
}

/** The place of a moment. */
export function momentLabel(line, seconds) {
    const word = wordAt(line, seconds);
    let says = "";
    if (isWaiting(line, seconds)) says = " (waiting)";
    else if (isAfterVoice(line, seconds)) says = " (after the voice)";
    else if (word >= 0 && bareWord(line.words[word][1])) says = ` "${bareWord(line.words[word][1])}"`;
    return `${seconds.toFixed(1)}s${says}: `;
}

/** The selected words as a note names them, or null if none are selected, or all. */
export function selectedWords(line, selection) {
    if (!selection || selection[1] - selection[0] + 1 === line.words.length) return null;
    const words = line.words.slice(selection[0], selection[1] + 1).map(([, word]) => word);
    const isLong = words.length > MOST_WORDS;
    const shown = isLong ? [...words.slice(0, SHOWN_AT_EACH_END), "...", ...words.slice(-SHOWN_AT_EACH_END)] : words;
    return bareWord(shown.join(" "));
}

/** The place of the selected words. */
export function stretchLabel(line, selection) {
    const start = line.words[selection[0]][0];
    const end = line.words[selection[1] + 1]?.[0] ?? line.voice_ends_s;
    return `${start.toFixed(1)}-${end.toFixed(1)}s "${selectedWords(line, selection)}": `;
}

/**
 * The place that a wish is for: the selected words, else the moment the film is at, else the whole line: before it
 * starts, after its voice, or when all of it is selected. name: how a heading calls it; null for the whole line.
 */
export function placeOf(line, seconds, selection) {
    const words = selectedWords(line, selection);
    if (words) return { label: stretchLabel(line, selection), name: `\u201c${words}\u201d`, isMoment: false };
    const hasMoment = seconds >= LINE_HAS_STARTED_S && wordAt(line, seconds) >= 0;
    if (selection || !hasMoment || isAfterVoice(line, seconds) && !isWaiting(line, seconds)) {
        return { label: WHOLE_LINE, name: null, isMoment: false };
    }
    const word = bareWord(line.words[wordAt(line, seconds)][1]);
    const says = isWaiting(line, seconds) ? ", while he waits" : word && `, \u201c${word}\u201d`;
    return { label: momentLabel(line, seconds), name: `${seconds.toFixed(1)} s${says}`, isMoment: true };
}

const rowsOf = text => text.trimEnd() ? text.trimEnd().split("\n") : [];

/** The wishes that a note has for a place, as { row, wish }; wish is "" where one can still be picked. */
export function wishesAt(text, label, known) {
    const start = label.trimEnd();
    return rowsOf(text).flatMap((content, row) => {
        const wish = content.slice(start.length).trim();
        return content.startsWith(start) && (wish === "" || known.includes(wish)) ? [{ row, wish }] : [];
    });
}

/**
 * The note after a wish was picked for a place. Picking it again takes it out. A place can have several flaws but only
 * one mood, so another mood replaces the one before.
 */
export function withWish(text, label, wish, moods, flaws) {
    const rows = rowsOf(text);
    const there = wishesAt(text, label, [...moods, ...flaws]);
    const same = there.find(each => each.wish === wish);
    const replaced = there.find(each => each.wish === "" || moods.includes(wish) && moods.includes(each.wish));
    if (same) rows.splice(same.row, 1);
    else if (replaced) rows[replaced.row] = label + wish;
    else rows.push(label + wish);
    return rows.join("\n");
}

/** The note with a new row for a place, to be written on. */
export function withPlace(text, label) {
    return [...rowsOf(text), label].join("\n");
}
