# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Saving notes in the database of a published page: page/js/store_claude.js, run by Node.js if there is one.

The other way of saving, through the server of this computer, is in test_review_site.py.
"""
from __future__ import annotations

import json
import shutil
import subprocess
import unittest

from screenpresence.review.site import PAGE_FILES

NODE = shutil.which("node")
MODULE = PAGE_FILES / "js" / "store_claude.js"
WITH_A_DATABASE = """
import { readFileSync } from "node:fs";
const said = {};
const entries = {};
let show = null;
const tellAll = () => show?.({ docs: Object.entries(entries).map(([id, entry]) => ({ id, data: () => entry })) });
const database = {
    collection: collection => ({
        onSnapshot: listener => { said.watched = collection; show = listener; tellAll(); },
        doc: id => ({
            set: async entry => { entries[id] = entry; tellAll(); },
            delete: async () => { delete entries[id]; tellAll(); },
        }),
    }),
};
globalThis.window = {};
const store = await import("data:text/javascript," + encodeURIComponent(readFileSync(process.argv[1], "utf8")));
said.elsewhere = await store.openClaudeStore();
said.keptElsewhere = await store.stateBeforeReload() ?? "nothing";
store.keepDuringReload(() => "drafts");

window.claude = { use: async name => name === "db" ? database : null };
const opened = await store.openClaudeStore();
const seen = [];
opened.watch("notes", notes => seen.push(Object.keys(notes)), () => {});
await opened.put("notes", "1_1@take", { choice: "good" });
await opened.put("notes", "2_1@take", { choice: "fix" });
await opened.remove("notes", "1_1@take");
said.seen = seen;
said.saved = entries;
said.full = opened.explain({ code: "quota_exceeded" });

window.claude = { use: async () => { throw new Error("no database"); } };
said.withoutDatabase = await store.openClaudeStore();
console.log(JSON.stringify(said));
"""


@unittest.skipUnless(NODE, "Node.js isn't installed")
class PublishedPage(unittest.TestCase):
    """store_claude.js, with a made-up window.claude."""

    def test_saving_in_a_database(self) -> None:
        """The page hears of every change; anywhere else this way of saving isn't offered."""
        command = [NODE, "--input-type=module", "-e", WITH_A_DATABASE, str(MODULE)]
        result = subprocess.run(command, capture_output=True, text=True, encoding="utf-8", check=False)
        self.assertEqual(result.returncode, 0, result.stderr)
        said = json.loads(result.stdout)
        self.assertIsNone(said["elsewhere"])
        self.assertEqual(said["keptElsewhere"], "nothing")
        self.assertIsNone(said["withoutDatabase"])
        self.assertEqual(said["watched"], "notes")
        self.assertEqual(said["seen"], [[], ["1_1@take"], ["1_1@take", "2_1@take"], ["2_1@take"]])
        self.assertEqual(said["saved"], {"2_1@take": {"choice": "fix"}})
        self.assertIn("full", said["full"])


if __name__ == "__main__":
    unittest.main()
