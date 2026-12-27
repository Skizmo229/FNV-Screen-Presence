// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The verdicts and notes: what is saved, what isn't yet, and saving it.
//
// A note belongs to a take of a line (noteId), so a line that is acted anew starts without a verdict, and the old note
// stays readable. Every change is a draft first. A draft is kept until it has been saved, also in the browser's own
// storage: a note is not lost if saving fails or the page is closed. Where notes are saved is not known here: see
// store.js.

import { state, tell } from "./state.js";
import { keepDuringReload } from "./store.js";

const SAVE_AFTER_MS = 700;          // of not writing
const TRY_AGAIN_MS = 5000;
const NOTES = "notes";
const ROUNDS = "rounds", GENERAL = "all";

let store = null;                   // null until it is known, or if there is none
let isStoreMissing = false;
let saved = {};                     // {note id: note}
let savedGeneral = { text: "" };
const drafts = {};                  // {note id: note}; GENERAL_DRAFT: the general note
const problems = {};                // {draft: why it isn't saved}
const saving = {};                  // {draft: the promise that all before it is done}
const timers = {};
const GENERAL_DRAFT = "*";

const storageName = () => `review-${state.page.who}-drafts`;

/** Under which name the notes on a line are kept. page_data.py makes the same. */
const noteId = line => `${line.id}@${line.take}${line.pair ? `-${line.pair.mark}` : ""}`;

/** What was said about a line itself. */
export const noteOf = line => drafts[noteId(line)] ?? saved[noteId(line)] ?? {};

/** The verdict on a line. One with the words and moods of another line is right as soon as that one is. */
export function verdictOf(line) {
    const own = noteOf(line).choice;
    if (own || !line.same_as) return own || "";
    const original = state.lines.find(other => other.id === line.same_as);
    return original && noteOf(original).choice === "good" ? "good" : "";
}

/** Whether something was written about a line; with a query, whether that is in it. */
export function hasNote(line, query = "") {
    const text = (noteOf(line).text ?? "").trim().toLowerCase();
    return !!text && text.includes(query);
}

/** What was said about other takes of a line, the newest first. */
export function earlierNotes(line) {
    return Object.entries(saved)
        .filter(([id, note]) => note.line === line.id && id !== noteId(line))
        .map(([, note]) => note)
        .sort((one, other) => (other.updated ?? "").localeCompare(one.updated ?? ""));
}

/** What goes for all lines. */
export const generalNote = () => (drafts[GENERAL_DRAFT] ?? savedGeneral).text ?? "";

/** How saving stands: { text, isBad }. Without a line it is about the general note. */
export function savingState(line = null) {
    const id = line ? noteId(line) : GENERAL_DRAFT;
    if (problems[id]) return { text: problems[id], isBad: true };
    if (isStoreMissing && drafts[id]) {
        return { text: "Kept in this browser only. Start the page with: python tools/sp.py review serve", isBad: true };
    }
    if (drafts[id] || saving[id]) return { text: "Saving", isBad: false };
    const updated = line ? saved[id]?.updated : savedGeneral.updated;
    return { text: "", isBad: false, updated };
}

// ---------------------------------------------------------------- changing

/** Changes the verdict, the version or the text of a line's note. It is saved after a moment. */
export function changeNote(line, change) {
    const { choice = null, text = "", version = "" } = noteOf(line);
    const about = { line: line.id, number: line.number, take: line.take, tab: line.tab, says: line.text.slice(0, 120) };
    keepDraft(noteId(line), { ...about, choice, text, version, ...change });
}

/** Changes the general note. */
export function changeGeneral(text) {
    keepDraft(GENERAL_DRAFT, { text });
}

function keepDraft(id, note) {
    drafts[id] = { ...note, updated: new Date().toISOString() };
    storeDrafts();
    clearTimeout(timers[id]);
    timers[id] = setTimeout(() => save(id), SAVE_AFTER_MS);
    tell("notes");
}

/** Keeps the drafts in the browser until they are saved. */
function storeDrafts() {
    keepDuringReload(() => drafts);
    try { localStorage.setItem(storageName(), JSON.stringify(drafts)); } catch { /* not every browser has it */ }
}

// ---------------------------------------------------------------- saving

const isEmpty = note => !note.choice && !(note.text ?? "").trim();

/** Saves a draft; one after the other, so that the last one stays. */
function save(id) {
    clearTimeout(timers[id]);
    const draft = drafts[id];
    if (!draft || !store) return;
    const place = id === GENERAL_DRAFT ? [ROUNDS, GENERAL] : [NOTES, id];
    const job = async () => {
        if (drafts[id] !== draft) return;       // a newer one is on its way
        try {
            await (isEmpty(draft) ? store.remove(...place) : store.put(...place, draft));
        } catch (error) {
            problems[id] = store.explain(error);
            timers[id] = setTimeout(() => save(id), TRY_AGAIN_MS);
            return;
        }
        if (id === GENERAL_DRAFT) savedGeneral = draft;
        else if (isEmpty(draft)) delete saved[id];
        else saved[id] = draft;
        if (drafts[id] === draft) delete drafts[id];
        delete problems[id];
        storeDrafts();
    };
    const done = (saving[id] ?? Promise.resolve()).then(job).then(() => {
        if (saving[id] === done) delete saving[id];
        tell("saving");
    });
    saving[id] = done;
    tell("saving");
}

/** Saves everything that isn't saved yet, at once. */
export function saveAll() {
    for (const id of Object.keys(drafts)) save(id);
}

// ---------------------------------------------------------------- the start

/** Takes back what wasn't saved when the page was closed. kept: the drafts that a reload has left. */
export function restoreDrafts(kept) {
    let stored = {};
    try { stored = JSON.parse(localStorage.getItem(storageName())) ?? {}; } catch { /* nothing was kept */ }
    Object.assign(drafts, stored, kept);
}

/** Takes the newer one of what is saved and a draft of before: another window may have gone on with the note. */
function dropOldDrafts(entries, idOf) {
    for (const [id, note] of Object.entries(entries)) {
        const draft = drafts[idOf(id)];
        if (draft && (note.updated ?? "") > draft.updated) delete drafts[idOf(id)];
    }
}

/** Shows what is saved in a store, and saves there from now on. */
export function useStore(opened) {
    store = opened;
    isStoreMissing = !opened;
    if (!opened) {
        tell("notes");
        return;
    }
    const lost = () => { store = null; isStoreMissing = true; tell("notes"); };
    opened.watch(NOTES, entries => {
        saved = entries;
        dropOldDrafts(entries, id => id);
        saveAll();
        tell("notes");
    }, lost);
    opened.watch(ROUNDS, entries => {
        savedGeneral = entries[GENERAL] ?? { text: "" };
        dropOldDrafts({ [GENERAL]: savedGeneral }, () => GENERAL_DRAFT);
        tell("notes");
    }, lost);
}
