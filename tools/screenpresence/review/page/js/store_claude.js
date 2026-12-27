// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Saves the notes in the database of a page that is published as an artifact on Claude's site. There the site gives the
// page an object `window.claude`; everywhere else it is missing, and nothing in this file does anything.

/** The store, or null if the page isn't there or has no database. */
export async function openClaudeStore() {
    let database = null;
    try {
        database = await window.claude?.use?.("db");
    } catch { /* it has none */ }
    if (!database) return null;
    return {
        watch(collection, show, lost) {
            database.collection(collection).onSnapshot(
                snapshot => show(Object.fromEntries(snapshot.docs.map(entry => [entry.id, entry.data()]))), lost
            );
        },
        put: (collection, id, entry) => database.collection(collection).doc(id).set(entry),
        remove: (collection, id) => database.collection(collection).doc(id).delete(),
        explain,
    };
}

function explain(error) {
    if (error?.code === "quota_exceeded") return "Not saved: the storage of this page is full. Your text is kept here.";
    if (error?.code === "resource_exhausted") return "Not saved yet: too many changes at once. It is tried again.";
    return "Not saved. Your text is kept here, and it is tried again.";
}

/** Has the site keep this when it loads a new version of the page by itself. */
export function keepDuringReload(getState) {
    window.claude?.hot?.snapshot?.(getState);
}

/** What was kept, once the site has the page ready. */
export async function stateBeforeReload() {
    const hot = window.claude?.hot;
    if (!hot) return undefined;
    return hot.ready ? new Promise(resolve => hot.ready(resolve)) : hot.data;
}
