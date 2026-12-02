// Dev state: puts a loaded save into the story, mission and flag state a test needs (XCX_DEV_STATE=<file>), so a
// mission step can be reached from any save without a reporter's save. Off without the variable; a development aid, not
// a player feature, so it has no xcx.ini key and no menu entry.
//
// The game keeps this state in its flag store, the same store its scripts read and write (natives getFlag1..16,
// setFlag1..16, getScenario, setScenario) and its conditions test (FLD_GameCondition). The store's get and set are
// main+0xc96d0 and main+0xc94a0 (width in bits, index[, value, notify]); both reach the store through three pointers
// from main+0x1F94DF8 ([[[main+0x1F94DF8] + 8]]), which lands inside the game data object (main+0x1DC1408) at +0x72E78.
// One array per width, each value packed into 32-bit words from the start of its array:
//   1 bit at +0x0, 2 bits at +0x2000, 4 bits at +0x2800, 8 bits at +0x3800, 16 bits at +0x5800, 32 bits at +0x6800.
// The story's progress (getScenario) is 16-bit value 1. A mission's state is a 2-bit value: the quest natives
// (main+0xd4020 sets, main+0xd5cbc tests) take its index from the mission's FLD_questlist row, column 0x14732b85 on a
// mission's own row and 0x917bcbe4 on a step row (a step row has a parent, prt_quest_id). 0 is not taken, 1 taken, 2
// done, 3 (seen on steps of a branch), as the conditions compare it (FLD_ConditionList_Quest min..max).
// FLD_ConditionList_Flag rows test a value of their width type (1, 2 or 4 bits) at an index.
//
// The file has one setting per line; '#' starts a comment:
//   scenario=<n>                 the story's progress (16-bit value 1)
//   flag:<bits>:<index>=<value>  bits 1, 2, 4, 8, 16 or 32; a mission's state is flag:2:<its index>
//   accept=<mission id>          adds the mission (FLD_questlist row) to the accepted list unless it is there
// xcx-db's tools/state_for.py writes such a file for a mission step, with each mission's index looked up.
//
// When: each time a save loads, once the store is quiet again, before the field reads it. A thread compares the store
// every POLL_MS; a load rewrites the whole store at once (LOAD_WORDS or more words change in one look, or the store
// moves), play changes a few values. The writes are the store's own, without the set function's notifications, so the
// game sees the values when it next reads them (a field load, a condition check). Loading a save again applies the
// file again, so progress made in the session is reset by a load. Each write is logged with the value it replaced.
//
// XCX_DEV_STATE_TRACE=1 logs every store change seen in play (up to TRACE_MAX a look), as "flag <bits>:<index> a -> b":
// what accepting a mission or finishing a step writes. It works without XCX_DEV_STATE.
// XCX_DEV_STATE_DUMP=<dir> writes the game data object to <dir>/gd_<s>.bin and the quest manager to
// <dir>/qm_<s>.bin every DUMP_MS, for comparing moments.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dev_state.h"
#include "host.h"
#include "platform/platform.h"

#define STORE_PTR 0x1F94DF8u   // main + this: [[[it] + 8]] is the flag store, 2.0.0 (build EC4ED46BBC4A9EBB)
#define STORE_SIZE 0x7800u     // the 32-bit array's length is not known; 1024 values are kept to
#define POLL_MS 20
#define LOAD_WORDS 64          // words changed in one look: a save loaded, not play
#define QUIET_LOOKS 2          // looks without a load before the file is applied
#define TRACE_MAX 32
#define MAX_SETTINGS 512
#define GAME_DATA 0x1DC1408u   // main + this: the game data object's pointer
#define DUMP_SIZE 0xB0000u
#define ACCEPTED 0x95728u        // game data + this: u16 mission ids in the order accepted, the mission log's list
#define ACCEPTED_MAX 4000u
#define ACCEPTED_COUNT 0x97668u  // game data + this: u32, the list's length
#define DUMP_MS 10000
#define QUEST_MANAGER 0x1DFC440u   // main + this: the quest manager's pointer (main+0xd4020 reads it)
#define QM_SIZE 0x10000u

typedef struct { uint32_t bits, index, value; } Setting;   // bits 0: accept mission <value>
typedef struct { uint32_t bits, off, count; } Region;

static const Region regions[] = {{1, 0x0, 0x10000}, {2, 0x2000, 0x2000}, {4, 0x2800, 0x2000},
                                 {8, 0x3800, 0x2000}, {16, 0x5800, 0x800}, {32, 0x6800, 0x400}};
enum { REGIONS = sizeof regions / sizeof regions[0] };

static Setting settings[MAX_SETTINGS];
static int nsettings;
static int trace;
static char file[1024];
static char dump_dir[1024];   // XCX_DEV_STATE_DUMP: the game data object written here every DUMP_MS

static const Region *region_of(uint32_t bits) {
    for (int i = 0; i < REGIONS; i++)
        if (regions[i].bits == bits) return &regions[i];
    return NULL;
}

// The region a store word (byte offset) belongs to.
static const Region *region_at(uint32_t off) {
    for (int i = REGIONS - 1; i >= 0; i--)
        if (off >= regions[i].off) return &regions[i];
    return &regions[0];
}

static uint32_t field_get(uint32_t word, uint32_t bits, uint32_t shift) {
    return bits == 32 ? word : (word >> shift) & ((1u << bits) - 1);
}

static int parse(const char *path) {
    uint64_t size = 0;
    uint8_t *text = plat_file_read(path, &size);
    if (!text) return rt_log("dev_state: cannot read %s", path), 0;
    char *s = malloc(size + 1);
    if (!s) rt_fatal("dev_state: out of memory");
    memcpy(s, text, size);
    s[size] = 0;
    free(text);
    int line_no = 0, bad = 0;
    for (char *line = s, *next; line && *line; line = next) {
        next = strchr(line, '\n');
        if (next) *next++ = 0;
        line_no++;
        char *hash = strchr(line, '#');
        if (hash) *hash = 0;
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        size_t n = strlen(p);
        while (n && (p[n - 1] == ' ' || p[n - 1] == '\t' || p[n - 1] == '\r')) p[--n] = 0;
        if (!*p) continue;
        Setting st = {0};
        char *end = NULL;
        if (!strncmp(p, "scenario=", 9)) {
            st = (Setting){16, 1, (uint32_t)strtoul(p + 9, &end, 0)};
        } else if (!strncmp(p, "accept=", 7)) {
            st = (Setting){0, 0, (uint32_t)strtoul(p + 7, &end, 0)};
        } else if (!strncmp(p, "flag:", 5)) {
            st.bits = (uint32_t)strtoul(p + 5, &end, 0);
            if (*end == ':') st.index = (uint32_t)strtoul(end + 1, &end, 0);
            if (*end == '=') st.value = (uint32_t)strtoul(end + 1, &end, 0);
            else end = NULL;
        }
        const Region *r = st.bits ? region_of(st.bits) : &regions[0];
        if (!end || *end || !r || st.index >= r->count || (st.bits && st.bits < 32 && st.value >> st.bits) ||
            (!st.bits && (!st.value || st.value > 0xFFFF))) {
            rt_log("dev_state: %s:%d: not understood: %s", path, line_no, p);
            bad++;
            continue;
        }
        if (nsettings == MAX_SETTINGS) {
            rt_log("dev_state: %s: more than %d settings, the rest are left out", path, MAX_SETTINGS);
            break;
        }
        settings[nsettings++] = st;
    }
    free(s);
    rt_log("dev_state: %s: %d settings%s", path, nsettings, bad ? ", some lines not understood" : "");
    return nsettings > 0;
}

static uint64_t store_address(uint64_t main_base) {
    uint64_t p = 0;
    if (!plat_mem_read(main_base + STORE_PTR, &p, 8) || !p || p >= RT_ADDRESS_LIMIT) return 0;
    if (!plat_mem_read(p + 8, &p, 8) || !p || p >= RT_ADDRESS_LIMIT) return 0;
    if (!plat_mem_read(p, &p, 8) || !p || p >= RT_ADDRESS_LIMIT) return 0;
    return plat_mem_readable(p, STORE_SIZE) ? p : 0;
}

// The store's word can be written: read-write, or frozen (read-write to the game; memory.c thaws it on the write).
static int writable(uint64_t addr) {
    uint64_t end;
    int st = plat_mem_state(addr & ~0xFFFull, (addr & ~0xFFFull) + 0x1000, &end);
    return st == PLAT_PROT_RW || (st == PLAT_PROT_READ && mem_frozen(addr & ~0xFFFull));
}

// accept=<id>: the mission joins the game data object's accepted list (the mission log's), as accepting it would.
static int accept(uint64_t data, uint32_t id) {
    uint32_t count = 0;
    uint16_t ids[ACCEPTED_MAX];
    if (!data || !plat_mem_read(data + ACCEPTED_COUNT, &count, 4) || count > ACCEPTED_MAX ||
        !plat_mem_read(data + ACCEPTED, ids, sizeof ids)) {
        rt_log("dev_state: accept %u: the accepted list cannot be read", id);
        return 0;
    }
    for (uint32_t k = 0; k < count; k++)
        if (ids[k] == id)
            return rt_log("dev_state: accept %u: already in the accepted list (%u of %u)", id, k + 1, count), 0;
    if (count == ACCEPTED_MAX || !writable(data + ACCEPTED + count * 2u) || !writable(data + ACCEPTED_COUNT))
        return rt_log("dev_state: accept %u: the accepted list cannot be written", id), 0;
    __atomic_store_n((uint16_t *)(uintptr_t)(data + ACCEPTED + count * 2u), (uint16_t)id, __ATOMIC_SEQ_CST);
    __atomic_store_n((uint32_t *)(uintptr_t)(data + ACCEPTED_COUNT), count + 1, __ATOMIC_SEQ_CST);
    rt_log("dev_state: accept %u: added to the accepted list (%u entries)", id, count + 1);
    return 1;
}

static void apply(uint64_t store) {
    int changed = 0;
    uint64_t data = 0;
    if (!plat_mem_read(ldr_module(0)->base + GAME_DATA, &data, 8) || data >= RT_ADDRESS_LIMIT) data = 0;
    for (int i = 0; i < nsettings; i++) {
        const Setting *st = &settings[i];
        if (!st->bits) {
            changed += accept(data, st->value);
            continue;
        }
        const Region *r = region_of(st->bits);
        uint32_t bit = st->index * st->bits;
        uint64_t addr = store + r->off + (bit / 32) * 4u;
        uint32_t shift = bit % 32;
        uint32_t mask = st->bits == 32 ? 0xFFFFFFFFu : ((1u << st->bits) - 1) << shift;
        if (!writable(addr)) {
            rt_log("dev_state: flag %u:%u cannot be written", st->bits, st->index);
            continue;
        }
        // The game may set a neighbouring value in the same word meanwhile: one compare-and-swap per write.
        uint32_t *w = (uint32_t *)(uintptr_t)addr, old = __atomic_load_n(w, __ATOMIC_RELAXED), next;
        do next = (old & ~mask) | ((st->value << shift) & mask);
        while (!__atomic_compare_exchange_n(w, &old, next, 0, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED));
        uint32_t was = field_get(old, st->bits, shift);
        if (was != st->value) changed++;
        rt_log("dev_state: flag %u:%u %u -> %u%s", st->bits, st->index, was, st->value,
               st->bits == 16 && st->index == 1 ? " (scenario)" : "");
    }
    rt_log("dev_state: applied %s, %d of %d values changed", file, changed, nsettings);
}

static void log_changes(const uint32_t *before, const uint32_t *after) {
    int logged = 0;
    for (uint32_t k = 0; k < STORE_SIZE / 4 && logged < TRACE_MAX; k++) {
        if (before[k] == after[k]) continue;
        const Region *r = region_at(k * 4);
        uint32_t per = 32 / r->bits, first = (k * 4 - r->off) * 8 / r->bits;
        for (uint32_t j = 0; j < per && logged < TRACE_MAX; j++) {
            uint32_t a = field_get(before[k], r->bits, j * r->bits), b = field_get(after[k], r->bits, j * r->bits);
            if (a != b) rt_log("dev_state: flag %u:%u %u -> %u", r->bits, first + j, a, b), logged++;
        }
    }
}

// The game data object as raw bytes, <dir>/gd_<seconds since start>.bin, for finding where something is kept by
// comparing two moments.
static void dump(uint64_t main_base, uint64_t now) {
    static uint8_t buf[DUMP_SIZE];
    uint64_t data = 0;
    if (!plat_mem_read(main_base + GAME_DATA, &data, 8) || !data || data >= RT_ADDRESS_LIMIT) return;
    uint32_t n = DUMP_SIZE;
    while (n && !plat_mem_read(data, buf, n)) n -= 0x1000;
    char path[1100];
    snprintf(path, sizeof path, "%s/gd_%05llu.bin", dump_dir, (unsigned long long)(now / 1000));
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fwrite(buf, 1, n, f);
    fclose(f);
    rt_log("dev_state: dumped %#x bytes of the game data object (%#llx) to %s", n, (unsigned long long)data, path);
    uint64_t qm = 0;   // the quest manager
    if (!plat_mem_read(main_base + QUEST_MANAGER, &qm, 8) || !qm || qm >= RT_ADDRESS_LIMIT) return;
    for (n = QM_SIZE; n && !plat_mem_read(qm, buf, n);) n -= 0x1000;
    snprintf(path, sizeof path, "%s/qm_%05llu.bin", dump_dir, (unsigned long long)(now / 1000));
    if (!(f = fopen(path, "wb"))) return;
    fwrite(buf, 1, n, f);
    fclose(f);
}

static void dev_thread(void *arg) {
    (void)arg;
    uint64_t main_base = ldr_module(0)->base, last_store = 0;
    static uint32_t prev[STORE_SIZE / 4], cur[STORE_SIZE / 4];
    int have_prev = 0, pending = 0, quiet = 0, loads = 0;
    uint64_t start = plat_now_ms(), next_dump = start + DUMP_MS;
    for (;; plat_sleep_ms(POLL_MS)) {
        if (dump_dir[0] && plat_now_ms() >= next_dump) {
            dump(main_base, plat_now_ms() - start);
            next_dump += DUMP_MS;
        }
        uint64_t store = store_address(main_base);
        if (!store) {
            have_prev = 0, last_store = 0;
            continue;
        }
        if (!plat_mem_read(store, cur, STORE_SIZE)) continue;
        int words = 0;
        if (have_prev && store == last_store)
            for (uint32_t k = 0; k < STORE_SIZE / 4; k++) words += prev[k] != cur[k];
        if (!have_prev || store != last_store || words >= LOAD_WORDS) {
            if (have_prev || store != last_store)
                rt_log("dev_state: load %d seen (store %#llx, %d words changed), scenario %u", ++loads,
                       (unsigned long long)store, words, (cur[0x5800 / 4] >> 16) & 0xFFFF);
            pending = nsettings > 0, quiet = 0;
            if (!loads) loads = 1;
        } else if (pending) {   // a look without a load; play may already write a value or two
            if (++quiet >= QUIET_LOOKS) {
                apply(store);
                pending = 0;
                plat_mem_read(store, cur, STORE_SIZE);   // the file's own writes are not play
            }
        } else if (words && trace) {
            log_changes(prev, cur);
        }
        memcpy(prev, cur, sizeof prev);
        have_prev = 1, last_store = store;
    }
}

void dev_state_start(void) {
    char t[8];
    trace = plat_getenv("XCX_DEV_STATE_TRACE", t, sizeof t) && t[0] == '1';
    if (plat_getenv("XCX_DEV_STATE", file, sizeof file) && file[0]) parse(file);
    plat_getenv("XCX_DEV_STATE_DUMP", dump_dir, sizeof dump_dir);
    if (!nsettings && !trace && !dump_dir[0]) return;
    if (!plat_thread_spawn(dev_thread, NULL, "dev_state", 128 << 10)) rt_log("dev_state: no thread, nothing applied");
}
