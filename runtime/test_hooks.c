// The test hooks' gate and shared pieces (test_hooks.h, docs/testing.md).
#include <stdio.h>
#include <string.h>

#include "cfg.h"
#include "host.h"
#include "romfs_mods.h"
#include "test_hooks.h"

#ifndef XCX_NO_TEST_HOOKS
int g_test_hooks;
#endif

// Every key of the test rows files (runtime/cfg_rows/test_*.inc), from the list tools/cfg_rows.py writes.
#define CFG_KEY(k) k,
#define CFG_INI(k, s) k,
#define CFG_ROW(k, s, d, v, l) k,
static const char *const test_keys[] = {
#include "test_keys_list.h"
    NULL,
};
#undef CFG_KEY
#undef CFG_INI
#undef CFG_ROW

int g_test_hide_ui;

static int value_set(const char *v) { return v && *v && strcmp(v, "0"); }

// Test keys come from the environment only, never from xcx.ini: a line in a player's xcx.ini must not turn on a hook
// that takes over the controller or writes settings (cfg_get also reads the file).
const char *test_key(const char *name) { return getenv(name); }

int test_key_set(const char *name) { return value_set(getenv(name)); }

void test_hooks_init(void) {
#ifndef XCX_NO_TEST_HOOKS
    char on[512] = "";
#endif
    for (int i = 0; test_keys[i]; i++) {
        char name[80];
        snprintf(name, sizeof name, "XCX_%s", test_keys[i]);
        if (!test_key_set(name)) continue;
#ifdef XCX_NO_TEST_HOOKS
        rt_log("test hooks: %s is set, but this build has no test hooks (built with --no-test-hooks)", name);
        return;
#else
        g_test_hooks = 1;
        size_t n = strlen(on);
        if (n < sizeof on) snprintf(on + n, sizeof on - n, "%s%s", n ? " " : "", name);
#endif
    }
#ifndef XCX_NO_TEST_HOOKS
    if (g_test_hooks) {
        rt_log("test hooks: on (%s)", on);
        if (!test_key_set("XCX_INI")) cfg_hold_saves();   // the file is the player's: write nothing to it
        __atomic_store_n(&g_test_hide_ui, test_key_set("XCX_HIDE_UI"), __ATOMIC_RELAXED);
    }
#endif
}

// ---- per frame
enum { FRAME_FNS = 16 };
static TestFrameFn frame_fns[FRAME_FNS];
static int n_frame_fns;
static int quit_asked;   // set where the overlay runs (the present), read on the guest render thread

void test_hooks_on_frame(TestFrameFn fn) {
    if (n_frame_fns < FRAME_FNS) frame_fns[n_frame_fns++] = fn;
    else rt_log("test hooks: more than %d frame functions; one is left out", FRAME_FNS);
}

void test_hooks_request_quit(void) { __atomic_store_n(&quit_asked, 1, __ATOMIC_RELEASE); }

static int saw_title;

int test_hooks_frame(uint64_t frame) {
    int in = test_world_loaded();   // every present, so the title is seen
    for (int i = 0; i < n_frame_fns; i++) frame_fns[i](frame);
    // the start-up milestones a test waits for, one line each time the title shows and each time a save starts
    // loading after it
    static int logged = -1;   // -1 nothing yet, 0 the title line, 1 the world line
    if (__atomic_load_n(&saw_title, __ATOMIC_RELAXED) && in != logged) {
        logged = in;
        rt_log(in ? "test hooks: world: loading a save (the title came first)" : "test hooks: world: at the title");
    }
    return __atomic_load_n(&quit_asked, __ATOMIC_ACQUIRE);
}

int test_world_loaded(void) {
    if (!romfs_game_in_world()) {
        __atomic_store_n(&saw_title, 1, __ATOMIC_RELAXED);
        return 0;
    }
    return __atomic_load_n(&saw_title, __ATOMIC_RELAXED);
}

// ---- plan lines from other files
enum { PLAN_OPS = 64 };
static struct { char name[24]; TestPlanOp run; } plan_ops[PLAN_OPS];
static int n_plan_ops;

void test_plan_op(const char *name, TestPlanOp run) {
    if (n_plan_ops == PLAN_OPS || strlen(name) >= sizeof plan_ops[0].name) {
        rt_log("test hooks: plan line %s not added", name);
        return;
    }
    snprintf(plan_ops[n_plan_ops].name, sizeof plan_ops[0].name, "%s", name);
    plan_ops[n_plan_ops++].run = run;
}

TestPlanOp test_plan_find(const char *name) {
    for (int i = 0; i < n_plan_ops; i++)
        if (!strcmp(plan_ops[i].name, name)) return plan_ops[i].run;
    return NULL;
}

// ---- hide the game's UI
// The images presented so far (a swapchain's few). Written on the guest render thread (nvnQueuePresentTexture), read
// per draw where the draws are prepared, which is the Vulkan replay thread with replay_async: an entry is written
// before the count that publishes it (release / acquire). A new window (nvnWindowInitialize) starts the list again,
// so a freed window texture's memory that comes back as a scene target is not skipped.
enum { UI_WIN = 8 };
static const void *ui_win[UI_WIN];
static int ui_nwin;

void test_hooks_note_present(const void *mem) {
    int n = __atomic_load_n(&ui_nwin, __ATOMIC_RELAXED);
    for (int i = 0; i < n; i++)
        if (ui_win[i] == mem) return;
    if (n == UI_WIN) {
        static int told;
        if (!told++) rt_log("test hooks: more than %d presented images; hide ui misses the others", UI_WIN);
        return;
    }
    ui_win[n] = mem;
    __atomic_store_n(&ui_nwin, n + 1, __ATOMIC_RELEASE);
}

void test_hooks_window_reset(void) { __atomic_store_n(&ui_nwin, 0, __ATOMIC_RELEASE); }

int test_hooks_ui_hidden(const void *target_mem) {
    if (!target_mem) return 0;
    int n = __atomic_load_n(&ui_nwin, __ATOMIC_ACQUIRE);
    for (int i = 0; i < n; i++)
        if (ui_win[i] == target_mem) return 1;
    return 0;
}

void test_hooks_set_hide_ui(int on) {
    // the plan runs in the present, the same thread that prepares the draws (with or without replay_async)
    __atomic_store_n(&g_test_hide_ui, on, __ATOMIC_RELAXED);
    rt_log("test hooks: hide ui %s", on ? "on (the game's UI draws are skipped)" : "off");
}

int test_hooks_hide_ui_on(void) { return __atomic_load_n(&g_test_hide_ui, __ATOMIC_RELAXED); }
