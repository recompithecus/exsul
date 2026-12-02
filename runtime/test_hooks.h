// Test hooks: what lets a run drive the game with no player (a virtual gamepad, a test plan, pinned settings, clean
// pictures). docs/testing.md describes them for people writing tests.
//
// Off, they cost nothing measurable: every place on a hot path (per draw, per present, per frame, per input poll)
// is one TEST_HOOKS_ON() test of a global that is set once at start-up, the same pattern as FN_ENTER's g_fnprof
// (cpu.h), and the hooks' own code runs only behind it. tests/test_hooks_gate_test.py fails when a hot-path file
// calls into a hook without that test. The one check that is not ours: ImGui's own test-engine item hooks
// (IMGUI_ENABLE_TEST_ENGINE, tools/build_game.py) test ImGui's TestEngineHookItems flag at each item while the overlay
// lays out a frame; only a plan with a padpress line sets it. Built with -DXCX_NO_TEST_HOOKS (tools/build_game.py
// --no-test-hooks), TEST_HOOKS_ON() is the constant 0 and the compiler removes every site, ImGui's hooks are not built,
// XCX_INI is not read, and the hook functions are left with no callers. test_world_loaded stays in use: the input
// script's "every ... until world" lines (input.c) are not a test hook and work in every build.
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef XCX_NO_TEST_HOOKS
#define TEST_HOOKS_ON() 0
#else
extern int g_test_hooks;   // 1 when any key of a runtime/cfg_rows/test_*.inc file is set; set once by test_hooks_init
#define TEST_HOOKS_ON() __builtin_expect(g_test_hooks, 0)
#endif

// main.c, once the settings are read and the log is open: sets g_test_hooks and logs the keys that set it.
void test_hooks_init(void);
// A test key is set when its value in the environment is anything but empty or "0"; test keys are never read from
// xcx.ini. Every hook asks this, so a key means the same everywhere. Without XCX_INI, a run with the hooks on writes
// no settings file at all (cfg_hold_saves).
int test_key_set(const char *name);       // set in the environment, to anything but "" or "0"
const char *test_key(const char *name);   // its value from the environment, or NULL

// Once per presented frame, behind TEST_HOOKS_ON() (boot.c rt_frame_presented, on the guest render thread): the frame
// functions below, in the order they were added. Returns 1 when a test asks the game to quit (the plan ended).
int test_hooks_frame(uint64_t frame);
typedef void (*TestFrameFn)(uint64_t frame);
void test_hooks_on_frame(TestFrameFn fn);   // a hook's own per-frame work; at start-up, before the first frame
void test_hooks_request_quit(void);         // the next test_hooks_frame returns 1

// Test plan lines that live outside the menu (ui/menu.cpp has the plan's runner and its own lines; docs/testing.md
// lists them all). run gets the rest of the line and the presented frame, and returns 0 to go on with the next line
// at once, n > 0 to go on n frames later, or -1 to run this line again next frame. Added at start-up, before the plan
// is read (the menu reads it at its first frame). Plan lines run in the present (ui/menu.cpp menu_overlay_frame): the
// guest render thread, or the Vulkan replay thread with replay_async; state they share with a frame function (guest
// render thread) needs atomics.
typedef int (*TestPlanOp)(const char *args, uint64_t frame);
void test_plan_op(const char *name, TestPlanOp run);
TestPlanOp test_plan_find(const char *name);

// 1 once a save is loading or loaded: the game has shown the title and then started reading the world's files. Unlike
// romfs_game_in_world (which counts "not known yet" as in the world), it waits for the title first. Each call that
// finds the game outside the world records the title, so a caller that asks from the start sees the change: the test
// hooks at every present, and the input script's "every ... until world" lines in any build.
int test_world_loaded(void);

// Hide the game's UI (XCX_HIDE_UI=1, or the plan's "hideui on|off"): XCX draws its whole UI into the image it presents,
// after the scene, and the scene never draws there, so every draw whose first color target is a presented image is
// skipped. nvn_api_obj.c notes each presented image; vk_exec_draw.c asks per draw, only while g_test_hide_ui is set.
// Both behind TEST_HOOKS_ON().
extern int g_test_hide_ui;   // XCX_HIDE_UI set at start-up, then the plan's hideui lines
void test_hooks_note_present(const void *mem);
void test_hooks_window_reset(void);   // nvnWindowInitialize: a new window, so the list starts again
int test_hooks_ui_hidden(const void *target_mem);
void test_hooks_set_hide_ui(int on);
int test_hooks_hide_ui_on(void);

#ifdef __cplusplus
}
#endif
