# Releasing

This page is the checklist for a new version.

1. **Say what is new** in [CHANGELOG.md](../CHANGELOG.md), and raise the version in `packaging/package.py` and
   `plugin_main.cpp`.
2. **Build everything anew:** `build`, `faces all`, `cameras`, `menu`, `menu docs`, `mod`.
3. **Test:** `test`. All of them pass.
4. **Look at it in the game,** with nothing but xNVSE, and with a large mod list. [TESTING.md](TESTING.md#in-the-game)
   has the list of places to go.
5. **Pack:** `package`. It refuses what isn't complete, and it checks what it has packed.
6. **Update the page** from [nexus-description.md](nexus-description.md), with the numbers that have changed.
7. **Upload** both files. On Nexus Mods the mod carries the tag "AI-Generated Content", because Mr. House's videos are;
   see the section "How it was made" of the README.
