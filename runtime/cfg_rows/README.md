# Settings rows

Every setting the runtime knows has one row here: its key, its `xcx.ini` section and, for a setting the F1 menu
shows, its default, its values and whether it applies at once. `runtime/cfg.c` collects the rows into its table
(`cfg_meta`, `cfg_value`, `cfg_bool`, ...); `tools/build_game.py` writes `cfg_rows_list.h`, an `#include` of every
`*.inc` file here in file-name order (`tools/cfg_rows.py`).

One file per area or feature, so two changes that add settings touch different files. A new feature with settings of
its own adds its own file (`shadows.inc`, `mod_state.inc`) rather than lines in a shared one; nothing else lists the
files.

A file named `test_<feature>.inc` holds test hook keys ([docs/testing.md](../../docs/testing.md)): setting any of them
turns the test hooks on for that run (`runtime/test_hooks.c` collects them from `test_keys_list.h`, which
`tools/cfg_rows.py` writes beside `cfg_rows_list.h`).

## Rows

```c
CFG_KEY("NAME")                                   // a name the runtime reads; no section, no menu row
CFG_INI("NAME", "section")                        // also an xcx.ini section, no menu row (the bind_ keys)
CFG_ROW("NAME", "section", "default", "values", LIVE)   // a setting the menu shows
```

- The key is upper case, without `XCX_`. The environment variable is `XCX_NAME`; in `xcx.ini` the key may be written in
  any case, with or without the prefix (lower case by convention).
- The section is where `cfg_set` writes a key the player's `xcx.ini` lacks: one of `xcx.ini.example`'s sections
  (`tests/ini_sections_test.py`). `NULL` for none.
- `default`: what `cfg_value` returns when the key is unset; `""` for a setting with no fixed default (the consumer
  reads `cfg_get` and keeps an "unset" branch).
- `values`: `"0|1"`, `"mailbox|fifo|immediate"`, a range `"0..300"`, or `NULL` for free text.
- `LIVE`: applies at once; `RESTART`: read at start (the menu says "after restart").
- Each line is one row; `//` comments may follow it or stand on their own line. Nothing else goes in these files: the
  tests read them as the compiler does.

A key read with `cfg_value`, `cfg_int`, `cfg_double` or `cfg_bool`, or shown by a menu row, needs a `CFG_ROW` (without
one, `cfg_value` stops the game with "has no row in the settings table"). A key read with `cfg_get` needs at least a
`CFG_KEY`, or its `xcx.ini` line is logged as unknown. The patch sets' keys in `generated/` are rows here too (not Dawn
and dusk's four, whose sets follow its settings alone from `dawn_dusk.c` `rt_dawn_dusk_init` on).

## Checks

- `python tests/cfg_rows_test.py`: every row parses, no key has two rows, and every key the code in `runtime/` reads
  through the settings functions or a menu row has the row it needs. No game files.
- `python tests/ini_sections_test.py`: the sections agree with `xcx.ini.example`.
- `python tests/cfg_rows_identity.py REV`: the table, `xcx.ini.example`'s layout and the menu's row order of `REV`
  against the working tree, for a change meant to keep them (needs clang).
