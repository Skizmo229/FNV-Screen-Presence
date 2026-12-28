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
7. **Upload** what has changed; the videos often stay as they are. For each file Nexus Mods asks for a name and a
   version. The name has no version in it, and only letters and spaces: `Screen Presence` and `Screen Presence Videos`.
   The version is the number alone, such as `1.0.3`, and the page gets the same one. Nexus Mods makes the name of the
   download from these, and Mod Organizer guesses the name of the mod from that. In a file that was uploaded in October,
   November or December it takes the month for the number of the mod, and the guess ends in numbers whatever the name
   is. On Nexus Mods the mod carries the tag "AI-Generated Content", because Mr. House's videos are; see the section
   "How it was made" of the README.
