// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Where notes are saved: chosen by itself when the page starts.
//
// A store has these functions; those that save return a promise:
//
//     watch(collection, show, lost)   calls show({id: entry}) now and whenever something has changed
//     put(collection, id, entry)      saves an entry
//     remove(collection, id)          takes it away
//     explain(error)                  says to the reader why an entry wasn't saved

import * as claude from "./store_claude.js";
import { openServerStore } from "./store_server.js";

/** The page's own database if it is published on Claude's site, else the server of this computer, else null. */
export async function openStore() {
    return await claude.openClaudeStore() ?? await openServerStore();
}

export const { keepDuringReload, stateBeforeReload } = claude;
