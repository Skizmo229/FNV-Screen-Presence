// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Small helpers for the page's elements.

/** The element with this id. */
export const $ = id => document.getElementById(id);

/** A new element with these properties and children; children that are null are left out. */
export function element(tag, properties = {}, ...children) {
    const made = Object.assign(document.createElement(tag), properties);
    made.append(...children.filter(child => child != null));
    return made;
}

/** Shows whether a button is pressed. */
export function press(id, isPressed) {
    $(id).setAttribute("aria-pressed", isPressed);
}

/** A moment as people write it, from its ISO form. */
export function shortTime(iso) {
    const date = new Date(iso);
    if (isNaN(date)) return "";
    return date.toLocaleString([], { day: "numeric", month: "short", hour: "2-digit", minute: "2-digit" });
}
