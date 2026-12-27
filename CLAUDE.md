# Screen Presence: notes for AI sessions

Screen Presence is a mod for Fallout: New Vegas: an xNVSE plugin (`ScreenPresence.dll`) that plays lip-synced videos of
Mr. House on his screen and draws the faces of the Securitrons live. There is no .esp.

- `README.md` is for players. For development: `CONTRIBUTING.md` (the conventions; follow them), `docs/ARCHITECTURE.md`
  (which file does what), `docs/GLOSSARY.md`, `docs/BUILDING.md`, `docs/TESTING.md`.
- One command line for everything: `python tools/sp.py --help`.
- `local.toml` says where the game, the workspace and Mod Organizer are on this computer. If there is a
  `CLAUDE.local.md`, read it: it holds what belongs to the owner's machine.

## Rules

- **Nothing of the game goes into the repository:** no textures, voices, dialogue text, saves or videos. `.gitignore`
  keeps out the usual files; check anything new.
- **Nothing of anybody's computer** goes into tracked files: no paths, names, accounts or links to private pages.
- **A change to what is drawn or said has to be seen by the owner** before it counts as done: a line of dialogue that
  has been approved keeps its look until somebody asks for a change.
- **Don't patch the game's code.** The plugin changes data and gives it back.
- **Measure before you claim.** The plugin's tests print times and compare pictures; a change of the look is compared
  picture by picture with the state before.
- Commit only when asked.
