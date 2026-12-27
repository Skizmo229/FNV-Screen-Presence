// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The note that goes for all lines, and a copy of all notes as text.

import { $, element } from "./dom.js";
import { changeGeneral, generalNote, hasNote, noteOf, saveAll, savingState, verdictOf } from "./notes.js";
import { showSaving } from "./note_box.js";
import { on, state } from "./state.js";
import { verdictName } from "./verdicts.js";

const SHOWN_LETTERS = 60;
const SHOWN_MS = 1600;

/** Everything that was said, a line for each line. */
function allNotes() {
    const rows = [state.page.title, ""];
    if (generalNote().trim()) rows.push(`In general: ${generalNote().trim()}`, "");
    for (const line of state.lines) {
        const verdict = verdictOf(line);
        if (!verdict && !hasNote(line)) continue;
        const says = verdictName(line, { ...noteOf(line), choice: verdict }) || "not judged";
        const text = hasNote(line) ? `. ${noteOf(line).text.trim().replace(/\n+/g, " / ")}` : "";
        rows.push(`${line.number}. [${line.id}] "${line.text.slice(0, SHOWN_LETTERS)}": ${says}${text}`);
    }
    return rows.join("\n");
}

/** Puts a text on the clipboard; whether it worked. */
async function copy(text) {
    try {
        await navigator.clipboard.writeText(text);
        return true;
    } catch {       // not allowed in every frame: then the old way
        const box = element("textarea", { value: text });
        document.body.append(box);
        box.select();
        const isCopied = document.execCommand("copy");
        box.remove();
        return isCopied;
    }
}

/** Connects the general note and the button. */
export function setUpGeneral() {
    const box = $("general");
    box.addEventListener("input", () => changeGeneral(box.value));
    box.addEventListener("blur", saveAll);
    const draw = () => {
        if (box.value !== generalNote()) box.value = generalNote();
        showSaving($("general-saved"), savingState());
    };
    on("notes", draw);
    on("saving", draw);
    $("copy").onclick = async () => {
        $("copy").textContent = await copy(allNotes()) ? "Copied" : "That didn't work";
        setTimeout(() => { $("copy").textContent = "Copy all notes"; }, SHOWN_MS);
    };
}
