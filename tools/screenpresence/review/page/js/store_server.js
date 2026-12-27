// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Saves the notes through the small web server that shows the page (server.py). It keeps them in the workspace.

/** The store, or null if the page comes from another server. */
export async function openServerStore() {
    let contents = await load();
    if (!contents) return null;
    const watchers = [];
    const showAll = () => { for (const [collection, show] of watchers) show(contents[collection] ?? {}); };

    // Another window may have written something meanwhile
    document.addEventListener("visibilitychange", async () => {
        if (document.visibilityState !== "visible") return;
        const now = await load();
        if (now) {
            contents = now;
            showAll();
        }
    });

    return {
        watch(collection, show) {
            watchers.push([collection, show]);
            show(contents[collection] ?? {});
        },
        put: (collection, id, entry) => send("PUT", collection, id, entry),
        remove: (collection, id) => send("DELETE", collection, id),
        explain: () => "Not saved: is the server still running? Your text is kept here and saved when it is back.",
    };
}

/** All notes, or null. */
async function load() {
    try {
        const response = await fetch("notes.json", { cache: "no-store" });
        const isJson = response.headers.get("Content-Type")?.startsWith("application/json");
        return response.ok && isJson ? await response.json() : null;
    } catch {
        return null;
    }
}

/** Sends a change. keepalive: it still arrives when the page is being closed. */
async function send(method, collection, id, entry) {
    const response = await fetch(`notes/${collection}/${encodeURIComponent(id)}`, {
        method,
        keepalive: true,
        headers: { "Content-Type": "application/json" },
        body: entry && JSON.stringify(entry),
    });
    if (!response.ok) throw new Error(`the server said ${response.status}`);
}
