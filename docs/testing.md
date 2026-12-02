# Test hooks

The test hooks let a run drive the game with no controller and no person at the keyboard: a virtual gamepad, a test
plan that opens the menu, presses buttons and takes pictures, and a settings file of the test's own. They are for
checking a change in the real game, unattended, on your own machine (they need the game files and a GPU, so they do
not run in CI).

They are built into every build and cost nothing while no test key is set (see [Cost when off](#cost-when-off)).

## Turning them on

Every key in a `runtime/cfg_rows/test_*.inc` file is a test key. Setting any of them in the environment (or with
`--set`, which sets it there) to anything but empty or `0` turns the test hooks on for that run. Test keys are read
from the environment only, never from `xcx.ini`: the fake pad takes over the controls and the menu, so a line in a
player's `xcx.ini` must not be able to turn it on. The one value read through the settings is `XCX_TEST_GPU_NAME`,
once the hooks are on, so a plan's `set` line can change it. The log says when the hooks are on:

```
test hooks: on (XCX_FAKE_PAD XCX_MENU_TEST_CAL)
```

| Key | What it does |
|---|---|
| `XCX_INI=<file>` | Read and write that file instead of `xcx.ini` next to `xcx.exe`, so a test that changes settings leaves the player's file alone. Without it, a run with the test hooks on writes no settings file at all: whatever changes a setting (a plan line, a menu row, F11's window size), the change holds for that run only, and the log says so once. |
| `XCX_FAKE_PAD=1` | An SDL virtual gamepad stands in for a controller. Real controllers are ignored, and so are the keyboard and the mouse, by the game's controls and by the menu (F1, Esc, F10 and F2 do nothing), so a person at the machine does not steer the run. F11 still switches the window mode, and typing still reaches the game's own text entry. Its sticks rest until the plan moves them. |
| `XCX_FAKE_PAD=<file>` | The same, with stick positions from a file: lines `<frame> <lx> <ly> <rx> <ry>` (raw SDL axes, -32768..32767, y down), each from that presented frame on, in any order. |
| `XCX_MENU_TEST_CAL=<file>` | A test plan (below). |
| `XCX_MENU_TEST_CAL_AT=<frame>` | The presented frame the plan starts at (default 600). |
| `XCX_MENU_TEST_DIR=<folder>` | Where the plan's pictures go (default: the current folder). A diagnostics key, not a test key: it does not turn the hooks on by itself. |
| `XCX_MENU_GEOM=1` | Log each menu row's value column as drawn (`menu: row geom <key>: ...`); the plan's `click` needs it. |
| `XCX_TEST_GPU_NAME=<text>` | The first graphics card shows under this name, to see a long value in the menu. Read through the settings once the hooks are on, so a plan's `set` line can change it during the run. |
| `XCX_HIDE_UI=1` | Skip the game's UI draws (HUD, minimap, prompts) and the plan's box, for clean pictures. |

The menu's older test switches (`XCX_MENU_TEST`, `XCX_MENU_TEST_SET`, `XCX_BUG_REPORT_TEST`, `XCX_SWKBD_TEST`) and the
input script (`XCX_INPUT_SCRIPT`, [controls.md](controls.md#scripted-input)) work as before and do not turn the test
hooks on. With `XCX_FAKE_PAD`, an input script's stick lines move the virtual gamepad's raw sticks, so they pass
through the stick deadzone and calibration like a controller's. `tools/input/load_save_fast.txt` gets from the title
into the first save as fast as the title allows (a press `every` few ticks `until world`).

## Test plans

A plan is a text file, one action per line. A `#` at the start of a line, or one with a blank on each side, starts a
comment; a `#` inside a name (`##reset`, `KEY#cell`) is part of it. It runs in one boot: from its start frame, each
line runs once the one before it is done. After the last line the test's `XCX_INI` is written (without `XCX_INI`, no
settings file is) and the game quits, unless the plan says `stay`. Each step shows in a box at the top left (title, step number, what it checks,
and the live values of the `show` keys), and the log says what each line did, so a test reads its result from the log
and its pictures. A plan needs no `step` line; without one nothing is shown.

```
title Stick calibration
show STICK_CENTER_L STICK_CENTER_R
step drift Calibrate with the left stick resting off center
pad 1200 -800 0 0
cal
probe after
shot result
```

| Line | Does |
|---|---|
| `step <name> <what>` | A new step: logged as `menu: test step <i>/<n> <name>: <what>`, shown in the box. Opens the menu on Controls unless the plan has `nomenu`. |
| `count <first> <total>`, `title <text>`, `show <KEY>...`, `boxscale <percent>`, `runpct <n>` | How the box numbers and titles the steps, which settings it lists (up to 8), its size (50 to 300 %), and how far a longer run is (0 to 100). |
| `nomenu`, `stay` | Steps leave the menu as it is; the game keeps running after the last line. |
| `set <KEY>=<value>` | Change a setting as the menu would (`XCX_` optional); `-` resets it. A key the environment sets keeps the environment's value. |
| `pad <lx> <ly> <rx> <ry>`, `wobble <axis> <amp>`, `unplug`, `plug` | The fake pad's sticks, an axis (0 to 3) that jitters every 3 frames, the pad unplugged and back (the plan goes on once the pad reads again). |
| `button <NAME>[+<NAME2>] [frames]` | Switch button(s) held on the fake pad for that many frames (default 6): A, B, X, Y, L, R, ZL, ZR, PLUS, MINUS, LEFT, UP, RIGHT, DOWN, LCLICK, RCLICK. |
| `padpress <label>[ @n]` | Press the menu button shown as `<label>` (the n-th from the top when several are) the way a player would: the fake pad's D-pad steers the cursor there, then A. It finds the buttons ImGui draws with that label, such as Continue and Quit game; the settings rows draw their own text, so `focus` reaches those. The cursor has to be able to get there with the D-pad: from the Controls tab's binding table it can't, so open another tab first. |
| `click <XCX_KEY> left\|right` | A mouse click on that row's arrow (needs `XCX_MENU_GEOM=1`). |
| `tab <name>\|off`, `focus <XCX_KEY>`, `close` | Open the menu on a tab (display, graphics, game, sound, controls, advanced, mods, cheats; another name is logged and opens Controls), put the cursor on a row, close the menu. |
| `cal [nowait]`, `calwait`, `clear` | The Controls tab's Calibrate and Clear buttons; each calibration also saves `menu-cal-<step>-<name>-<n>.png`. |
| `world <seconds>`, `scriptdone <seconds>`, `wait <frames>` | Wait until that long after the game starts loading a save (the title first), until that long after the input script's last press, or a number of frames. |
| `probe <label>` | Log the pad's raw and shaped sticks. |
| `shot <label>` | This frame as `menu-shot-<step>-<name>-<label>.png` in `XCX_MENU_TEST_DIR` (characters a file name can't hold become `_`). |
| `hideui on\|off` | As `XCX_HIDE_UI`, from this point (the plan waits 3 frames for it to reach the picture). |

Other parts of the runtime add their own lines (`test_plan_op` in `runtime/test_hooks.h`); a line nobody knows is
logged as not understood and skipped. A plan holds up to 1024 lines of up to 510 characters (line end not counted) (159 after the line's
name); a longer line, or the lines past the 1024th, are logged and left out. A line that waits gives up with a log
line and goes on: a calibration or a settings write after 120 s, a pad plugged back in after 120 s, the save's load
and the input script after 900 s.

## Running a test

`tools/run_game.py` runs a plan on a copy of a profile (never the real one), with the virtual gamepad, a settings
file of the run's own and a run folder for the log and the pictures, then checks the log. The same command works on
Windows and Linux:

```
python tools/run_game.py build/upd --plan tools/input/plans/stick_probe.txt --fast-title --expect "probe rest: pad 1 raw 0,0,0,0 shaped 0,0,0,0" --reject "plan line not understood"
```

| Option | Does |
|---|---|
| `--plan <file>` | The plan. The run ends after its last line, so `--seconds` is not needed; with `--seconds` as well, the run also ends at that game time. |
| `--tag <name>` | Names the run folder and the profile copy (`<build>/prof-<tag>`, deleted after the run). Default: the plan's file name without `.txt`. Letters, digits, `.`, `_` and `-`, starting and ending with a letter or digit. A second run with the same tag on the same build, or the same run folder, is refused while the first runs. The runner keeps that lock in one small `run-<hash>.lock` file in `build/run-slots` per tag and run folder used; the files are harmless and can be deleted when no run is going. |
| `--out <dir>` | The run folder (default `build/test-runs/<tag>`): `xcx.log`, `plan.txt`, `xcx.ini`, `input.txt` (the input script), the pictures. Emptied first; a folder that is not empty and was not made by `run_game.py` is refused. `--log <file>` puts the log elsewhere. |
| `--fast-title`, `--script <file>` | The input script that gets from the title into the save: `tools/input/load_save_fast.txt` (as fast as the title allows), or another one. Default `tools/input/load_save.txt` (fixed times). |
| `--save <backup>`, `--profile <dir>` | A folder of `build/save-backup` to swap into the profile copy, and the profile to copy (default `build/profile`). |
| `--ini <file>` | The run's settings (default: a copy of the build's `xcx.ini`, or an empty one). The run writes only its copy. Test keys in it do nothing: they come from the environment (`--env`). |
| `--expect <regex>`, `--reject <regex>` | Log lines that must, or must not, appear (repeatable). Each prints ok or FAIL with the line it matched. |
| `--env KEY=VALUE` | More settings for the run, in its environment (repeatable): the way to give it test keys. |
| `--timeout <s>` | Stop a run that never ends: default 1200 s with `--plan` (longer than one of the plan's own 900 s waits, so the game's line saying what it waited for usually comes first), none without. |
| `--real-pad` | No virtual gamepad: the controllers, keyboard and mouse reach the run. |
| `--mods` | Load the build's mod packages (`<build>/mods`, `XCX_MOD_DIR`). Without it the run gets an empty mod package folder, so the result does not depend on which packages are installed. Game-file mods already in the build's romfs index still apply. A run with `--seconds` or `--shot` loads no mod packages either way. |
| `--show` | On Windows, open the window on top; by default it opens behind the other windows. On Linux it always opens in front. |

The exit code is 124 when `--timeout` stopped the run, else the game's own when it is not 0 (on Linux, a game ended
by signal n gives 128 + n, as in the shell), else 1 when a check failed, else 0. `--ini`, `--out`, `--real-pad` and
`--mods` work only with `--plan`; without it the runner starts a `--seconds` run as before (no input but the script).

To run without the runner (under a debugger, say), set what it sets: `XCX_MENU_TEST_CAL` (the plan),
`XCX_MENU_TEST_DIR` (the run folder), `XCX_INI` (the run's settings), `XCX_FAKE_PAD=1`, `XCX_INPUT_SCRIPT`,
`XCX_ASSUME_FOCUS=1`, `XCX_BACKGROUND_WINDOW=1` and `XCX_MOD_DIR` (an empty folder), with `XCX_INPUT` unset, then start
`xcx.exe --profile <a profile copy>` (`./xcx` on Linux) in the build folder.

`tools/input/plans/` has two to start from, each with its command line at the top: `menu_tour.txt` (each tab of the
menu pictured, all but Cheats, which shows only with cheats on) and `stick_probe.txt` (the virtual gamepad's sticks
through the deadzone).

## Cost when off

The hooks are compiled into every build. With no test key set they cost one predicted-not-taken branch at each place
they hook into a hot path, the same pattern as the function profiler's `FN_ENTER`:

| Where | How often | The check |
|---|---|---|
| `vk_exec_draw.c`, the draw setup | every draw | `TEST_HOOKS_ON()` before the hide-UI test |
| `nvn_api_obj.c`, `nvnQueuePresentTexture` | every present | before noting the presented image |
| `boot.c`, `rt_frame_presented` | every frame | one call for all of the hooks' per-frame work |
| `input.c`, the gamepad read | every input poll | before the fake pad's update |
| `ui/menu.cpp`, the overlay frame | every frame | before the test plan |
| `ui/menu.cpp`, `ui/option_rows.cpp` | while the menu is open | before the plan's and the row log's work |
| ImGui's item code (`IMGUI_ENABLE_TEST_ENGINE`) | each menu item, while the overlay is drawn | ImGui's own `TestEngineHookItems` flag, which only a plan with `padpress` lines sets |

`TEST_HOOKS_ON()` tests a global set once at start-up (`runtime/test_hooks.c`). `tests/test_hooks_gate_test.py` (run
by the content guard workflow) fails when hook code is reached without it, so a later hook cannot add a cost
unnoticed; ImGui's checks are its own and sit outside that test (they run only while the F1 menu or another overlay is
drawn). They are the one part of the hooks that our switch does not gate: ImGui's item hooks are a compile-time
choice, and `padpress` needs them in the same build players run, so the default build keeps them. Their cost is
ImGui's flag test per item while the menu or an overlay is drawn. The item hooks ImGui calls are
implemented in `runtime/ui/menu.cpp`; ImGui's separate test engine is not used.
`tools/build_game.py --no-test-hooks` makes the test the constant 0, so the compiler drops every site, builds ImGui
without its hooks and leaves `XCX_INI` unread; the hook functions themselves are still compiled, with nothing calling
them. A run with a test key set then logs that the build has no test hooks.
