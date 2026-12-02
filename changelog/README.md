# Changelog entries

Every pull request adds one file here, `changelog/<pull request number>.md`, with the lines it adds to the release
notes. At release time `tools/gather_changelog.py` collects them into the release page and `CHANGELOG.md`.

```
area: Graphics
- A Bloom setting on the Graphics tab (#261, by TechnoOerba)
```

- **File name:** the pull request's number, like `261.md`. Open the pull request first, then add the file in a
  commit to it.
- **First line:** `area:` and one of the areas below.
- **Then one or two lines** (two at most), each starting with `- `: what a player notices, in the words of the release notes. Say
  what is fixed or new, not how ("Crash after landing in the Lin Express mission", not "Re-check a texture's storage
  after an unmap"). Name the setting and its tab for a new setting.
- **Issue numbers** in brackets at the end: `(#232)`, or `(#210, #211)`.
- **Credit:** `by <GitHub name>` for a contributor other than the maintainer, inside the same brackets:
  `(#208, by WarpedEdge)`, or `(by s-ilent)` without an issue.
- A pull request that changes nothing a player sees (build, tests, docs, developer tools) uses `area: Internal`.

## Areas

In the order of the release notes:

| Area | For |
|---|---|
| `Crashes` | crashes, hangs, black screens |
| `Graphics` | rendering bugs, graphics settings, ultrawide, HDR, upscalers |
| `Frame rate and pacing` | speed above 30 fps, pacing, VSync, CPU and GPU cost, the fps overlay |
| `Game and menus` | gameplay, the F1 menu and the game's own menus, controls, cheats, audio, languages |
| `Mods` | the mods folder, the Mods tab, mod formats and tools |
| `Setup and install` | Setup, updates, saves and install folders, Linux packages, RecompLauncher |
| `Internal` | builds, tests, docs, developer tools: on the release page only inside an HTML comment (seen while editing, not shown), in `CHANGELOG.md` under its own heading |

## Release notes

```sh
python tools/gather_changelog.py                   # the notes for everything not released yet
python tools/gather_changelog.py --since <tag>     # only what was added since a tag, for a test build (needs git)
python tools/gather_changelog.py --release 0.1.23  # also add them to CHANGELOG.md and delete the files
python tools/gather_changelog.py --check           # check the files' format
```

CI checks every file in this folder through `tests/changelog_test.py`, so a malformed entry fails its pull request.
`--release` refuses a version `CHANGELOG.md` already has, and changes nothing when any file is malformed.

The output is a starting point: edit it on the release page as needed.
