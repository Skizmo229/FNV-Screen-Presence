// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The list of lines with its search and filters, and above it the tabs and how far the reader has come.

import { $, element } from "./dom.js";
import { FILTERS, isFound, shownLines } from "./filters.js";
import { hasNote, noteOf, verdictOf } from "./notes.js";
import { on, state } from "./state.js";
import { verdictName } from "./verdicts.js";

const NEWS = { new: "New", changed: "Other pictures" };

/** What a line's news are called. */
export const newsName = line => NEWS[line.news] ?? "";

function drawProgress() {
    const { lines } = state;
    const count = verdict => lines.filter(line => verdictOf(line) === verdict).length;
    const verdicts = ["good", "minor", "fix"].map(verdict => [verdict, count(verdict)]);
    const judged = verdicts.reduce((sum, [, number]) => sum + number, 0);
    const wrong = lines.filter(line => verdictOf(line) === "fix");
    let says = `${judged} of ${lines.length} lines judged`;
    if (wrong.length) says += `, ${wrong.length} ${wrong.length === 1 ? "needs" : "need"} a fix`;
    const speeches = new Map(wrong.filter(line => line.remake).map(({ remake }) => [remake.speech, remake.credits]));
    if (speeches.size) says += ` (about ${[...speeches.values()].reduce((sum, credits) => sum + credits)} credits)`;
    $("done").textContent = says;
    $("meter").replaceChildren(...verdicts.map(([verdict, number]) => {
        const part = element("span", { className: verdict });
        part.style.width = `${100 * number / lines.length}%`;
        return part;
    }));
}

function drawTabs(openTab) {
    $("tabs").replaceChildren(...state.page.tabs.flatMap(([tab, title]) => {
        const lines = state.lines.filter(line => line.tab === tab);
        if (!lines.length) return [];
        const judged = lines.filter(line => verdictOf(line)).length;
        const button = element("button", { type: "button", onclick: () => openTab(tab) }, title,
            element("span", { textContent: `${judged}/${lines.length}` }));
        button.setAttribute("role", "tab");
        button.setAttribute("aria-selected", tab === state.tab && !state.query.trim());
        return [button];
    }));
    showOpenTab();
}

/** On a phone the tabs are one long row: scrolls it to the open one. */
function showOpenTab() {
    const tabs = $("tabs"), open = tabs.querySelector("[aria-selected=true]");
    if (open) tabs.scrollLeft = open.offsetLeft - tabs.offsetLeft - (tabs.clientWidth - open.offsetWidth) / 2;
}

function drawFilters() {
    const found = state.lines.filter(isFound);
    $("filters").replaceChildren(...FILTERS.flatMap(([name, title, test]) => {
        const count = found.filter(line => test(line)).length;
        if (!count && name !== state.filter && name !== "all") return [];
        const onclick = () => {
            state.filter = name;
            drawFilters();
            drawList();
        };
        const button = element("button", { type: "button", onclick }, `${title} ${count}`);
        button.setAttribute("aria-pressed", name === state.filter);
        return [button];
    }));
}

let openLine = null;

/** One line of the list. */
function listed(line) {
    const verdict = verdictOf(line);
    const marks = [verdictName(line, { ...noteOf(line), choice: verdict }), hasNote(line) ? "note" : ""];
    const news = element("span", { className: `news ${line.news ?? ""}`, textContent: newsName(line) });
    const button = element("button", { type: "button", onclick: () => openLine(line, true) },
        element("span", { className: "number", textContent: line.number }),
        element("span", {}, news, line.text, line.cue ? element("small", { textContent: line.cue }) : null),
        element("span", { className: `mark ${verdict}`, textContent: marks.filter(Boolean).join(" + ") }));
    button.dataset.id = line.id;
    return element("li", {}, button);
}

function drawList() {
    const lines = shownLines();
    const none = element("li", { className: "none", textContent: "No line fits. Change the filter or the search." });
    $("list").replaceChildren(...lines.length ? lines.map(listed) : [none]);
    markOpenLine();
}

/** Marks the open line, and scrolls the list to it if it can't be seen. */
function markOpenLine() {
    const list = $("list");
    for (const button of list.querySelectorAll("button")) {
        const isOpen = button.dataset.id === state.line?.id;
        button.setAttribute("aria-current", isOpen);
        const top = button.offsetTop;
        const isSeen = top >= list.scrollTop && top + button.offsetHeight <= list.scrollTop + list.clientHeight;
        if (isOpen && !isSeen) list.scrollTop = top - list.clientHeight / 3;
    }
}

/** Connects the list. open: opens a line and plays it if its second argument says so. */
export function setUpList(open) {
    openLine = open;
    const openTab = tab => {
        state.tab = tab;
        state.filter = "all";
        state.query = $("search").value = "";
        const lines = state.lines.filter(line => line.tab === tab);
        open(lines.find(line => !verdictOf(line)) ?? lines[0], false);
        draw();
    };
    const draw = () => {
        drawProgress();
        drawTabs(openTab);
        drawFilters();
        drawList();
    };
    $("search").addEventListener("input", () => {
        state.query = $("search").value;
        state.filter = "all";
        draw();
    });
    let shownTab = "";
    on("line", () => {
        if (state.tab !== shownTab) draw();
        else markOpenLine();
        shownTab = state.tab;
    });
    on("notes", () => {
        // While somebody writes a note, the list would only move under it
        if (document.activeElement !== $("note")) draw();
    });
    $("note").addEventListener("blur", draw);
}
