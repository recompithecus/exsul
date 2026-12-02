// See cheats.h. Guest addresses are host addresses (memory.c), so a cheat reads and writes the game's memory directly
// and the game's own pointers can be followed as they are. The checks in guest_write keep a wrong address from ending
// the game: on the console a cheat's bad write stops at the kernel, here it would be an access violation.
//
// Layout, under the mods folder of romfs_mods.c (XCX_MOD_DIR, else "mods" beside xcx.exe):
//   <mod>/cheats/<build id>.txt   a mod's cheats for one build of main (the NSO header's module id, 16 hex digits)
//   cheats-enabled.txt            "<mod>\t<cheat>" per switched-on cheat; the built-in ones use CHEATS_BUILTIN
//
// A cheat that changes code cannot run here as it does on the console: the game's code was compiled to x86-64 at setup
// and its ARM words never run again. The setup builds such cheats into the game instead (tools/cheats.py: each one a
// patch set, recomp/patches.py) and lists what it built in build-cache/cheats.status beside xcx.exe, one line per cheat:
//   <name hash> <content hash> <kind> <buttons> <note>     (tab separated; see tools/cheats.py)
// A cheat is matched to its line by the name hash (FNV-1a of "<mod>/<cheat>"), and switching it flips its set
// (rt_patch_switch). A "key" cheat's set is on only while its buttons are held. A cheat whose content hash differs was
// edited after the setup ran, so its set is stale and it stays off until the setup runs again.
//
// A "mixed" cheat writes instructions among button conditions and data opcodes (a hook whose code cave saves a pointer,
// then data opcodes that change what it points at; a cave rewritten while a button is held). The interpreter runs it,
// its instruction writes landing in a shadow of the words it writes (code_store), and after each pass the patch set
// whose state the shadow holds is on (apply_mixed): the setup made one set per state of those words.
#include "cheats.h"
#include <ctype.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfg.h"
#include "host.h"
#include "romfs_mods.h"
#include "platform/platform.h"

#define PERIOD_MS 83   // 12 passes a second, as Atmosphere runs cheats and as they are written for
#define STATE_FILE "cheats-enabled.txt"
#define PATH_CAP 4200

// The port's own cheats, for the 2.0.0 update (build BUILTIN_BUILD): tools/data/cheats/<build>.txt, the community
// cheat list (its first lines credit the authors) with plain names, embedded here. The setup builds its code cheats in
// from the same file (tools/cheats.py --builtin), so the two agree on every name and hash. Its Max Funds is the port's
// own: the game data object's pointer is at main + 0x1DC1408, null until a save is loaded, which the 1 opcode tests
// first; in that object Funds are a u32 at +0x1B5CC, which the game caps at 99,999,999.
#define BUILTIN_BUILD "EC4ED46BBC4A9EBB"
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"   // the runtime builds as C17; clang has #embed in every mode
static const char builtin_text[] = {
#embed "../tools/data/cheats/EC4ED46BBC4A9EBB.txt"
};
#pragma clang diagnostic pop

typedef struct {
    int set;            // the patch set of a CHEAT_PATCHED cheat, else -1
    uint32_t buttons;   // a "key" cheat's buttons, else 0
    const char *note;   // why a CHEAT_UNSUPPORTED cheat cannot be built in (owned by the status lines)
    // A mixed cheat: the words its instruction writes go to (guest addresses), their values as the game has them and
    // as the cheat last wrote them; per patch set, the value each word must hold for it (any, where `any` is set).
    int nwords, nsets, on;   // on: the set now switched on, -1 none
    uint64_t *addr;
    uint32_t *init, *shadow, *want, *any;   // want / any: nsets rows of nwords
    int *sets;
    char key[9];   // the name hash, as the status file has it
} CodeCheat;

// A combination set of tools/cheats.py (combine): two or more code cheats of one file that replace the same instruction,
// each with its own words, of which the game can run only one. The combination's words do what all of them do; it is
// on while all of them are, and comes first among the site's alternatives, so it runs in their place.
typedef struct {
    int set, n;
    int *members;   // cheat indexes in the source
} Combo;

typedef struct {
    char *name;   // the mod folder, or CHEATS_BUILTIN
    CheatFile cheats;
    CodeCheat *code;   // per cheat
    Combo *combos;
    int ncombos;
} Source;

typedef struct { char key[9], content[9], kind[16]; uint32_t buttons; char *note; } StatusLine;

static PlatMutex lock = PLAT_MUTEX_INIT;   // sources and the enabled flags, against the cheat thread
static Source *sources;
static int nsources, other_builds, started;
static char build_id[17];
static char **state;   // the lines of cheats-enabled.txt
static int nstate;
static uint64_t code_end;   // main's code and read-only data end here
static _Atomic uint64_t keys;
static _Atomic int allowed;   // XCX_CHEATS: off, no cheat runs and every patch set is off
static StatusLine *status;  // build-cache/cheats.status
static int nstatus;

// ---- cheats-enabled.txt
static char *state_path(char *out, size_t cap) {
    const char *dir = romfs_mods_dir();
    if (!dir || snprintf(out, cap, "%s/%s", dir, STATE_FILE) >= (int)cap) return NULL;
    return out;
}

static char *state_line(const char *source, const char *cheat) {
    size_t n = strlen(source) + strlen(cheat) + 2;
    char *s = malloc(n);
    if (!s) rt_fatal("cheats: out of memory");
    snprintf(s, n, "%s\t%s", source, cheat);
    return s;
}

static int state_find(const char *line) {
    for (int i = 0; i < nstate; i++)
        if (!strcmp(state[i], line)) return i;
    return -1;
}

static void state_push(char *line) {
    char **grown = realloc(state, (size_t)(nstate + 1) * sizeof *grown);
    if (!grown) rt_fatal("cheats: out of memory");
    state = grown;
    state[nstate++] = line;
}

static void state_read(void) {
    char path[PATH_CAP];
    if (!state_path(path, sizeof path)) return;
    uint64_t n = 0;
    char *text = (char *)plat_file_read(path, &n);
    if (!text) return;
    for (uint64_t i = 0; i < n;) {
        uint64_t e = i;
        while (e < n && text[e] != '\n') e++;
        uint64_t b = e;
        while (b > i && text[b - 1] == '\r') b--;
        if (b > i && text[i] != '#') {
            char *s = malloc(b - i + 1);
            if (!s) rt_fatal("cheats: out of memory");
            memcpy(s, text + i, b - i);
            s[b - i] = 0;
            state_push(s);
        }
        i = e + 1;
    }
    free(text);
}

static void state_write(void) {
    char path[PATH_CAP];
    if (!state_path(path, sizeof path)) return;
    plat_file_mkdir_p(romfs_mods_dir());   // the built-in cheats need no mods, so the folder may not exist yet
    size_t n = 0;
    for (int i = 0; i < nstate; i++) n += strlen(state[i]) + 1;
    char *text = malloc(n + 1), *p = text;
    if (!text) rt_fatal("cheats: out of memory");
    for (int i = 0; i < nstate; i++) p += sprintf(p, "%s\n", state[i]);
    if (!plat_file_write_atomic(path, text, n)) rt_log("cheats: cannot write %s", path);
    free(text);
}

static void state_set(const char *source, const char *cheat, int on) {
    char *s = state_line(source, cheat);
    int at = state_find(s);
    if (on && at < 0) {
        state_push(s);
    } else {
        if (!on && at >= 0) {
            free(state[at]);
            state[at] = state[--nstate];
        }
        free(s);
    }
    state_write();
}

// ---- the folder
typedef struct { char **names; int n; } Names;

static int collect(const char *name, void *ctx) {
    Names *l = ctx;
    if (!strcmp(name, ".") || !strcmp(name, "..")) return 1;
    char **grown = realloc(l->names, (size_t)(l->n + 1) * sizeof *grown);
    char *copy = strdup(name);
    if (!grown || !copy) rt_fatal("cheats: out of memory");
    l->names = grown;
    l->names[l->n++] = copy;
    return 1;
}

static int name_order(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static Names list_sorted(const char *path) {
    Names l = {NULL, 0};
    plat_file_list(path, "", collect, &l);
    if (l.n) qsort(l.names, (size_t)l.n, sizeof *l.names, name_order);
    return l;
}

static void names_free(Names *l) {
    for (int i = 0; i < l->n; i++) free(l->names[i]);
    free(l->names);
}

static void read_build_id(void) {
    char path[PATH_CAP];
    uint8_t id[8];
    const char *exefs = rt_config()->exefs;
    if (!exefs || snprintf(path, sizeof path, "%s/main", exefs) >= (int)sizeof path) return;
    PlatFile *f = plat_file_open(path);
    if (!f) return;
    if (plat_file_pread(f, id, sizeof id, 0x40) == (int64_t)sizeof id)   // the NSO header's module id
        for (int i = 0; i < 8; i++) snprintf(build_id + i * 2, 3, "%02X", id[i]);
    plat_file_close(f);
}

static int is_this_build(const char *file) {
    if (!*build_id || strlen(file) != 20) return 0;
    for (int i = 16; i < 20; i++)
        if (tolower((unsigned char)file[i]) != ".txt"[i - 16]) return 0;
    for (int i = 0; i < 16; i++)
        if (toupper((unsigned char)file[i]) != build_id[i]) return 0;
    return 1;
}

// ---- build-cache/cheats.status
static uint32_t fnv(const char *s, size_t n) {
    uint32_t h = 0x811C9DC5;
    for (size_t i = 0; i < n; i++) h = (h ^ (uint8_t)s[i]) * 0x01000193;
    return h;
}

static void status_read(void) {
    for (int i = 0; i < nstatus; i++) free(status[i].note);
    free(status);
    status = NULL;
    nstatus = 0;
    char path[PATH_CAP];
    if (!plat_exe_path(path, sizeof path - 64)) return;
    char *cut = strrchr(path, '/'), *back = strrchr(path, '\\');
    if (back && (!cut || back > cut)) cut = back;
    if (!cut) return;
    strcpy(cut + 1, "build-cache/cheats.status");
    uint64_t n = 0;
    char *text = (char *)plat_file_read(path, &n);
    if (!text) return;
    for (uint64_t i = 0; i < n;) {
        uint64_t e = i;
        while (e < n && text[e] != '\n') e++;
        char line[1024];
        size_t len = e - i < sizeof line - 1 ? (size_t)(e - i) : sizeof line - 1;
        memcpy(line, text + i, len);
        line[len] = 0;
        if (len && line[len - 1] == '\r') line[--len] = 0;
        char *f[5] = {line, NULL, NULL, NULL, NULL};
        for (int k = 1; k < 5 && f[k - 1]; k++) {
            char *t = strchr(f[k - 1], '\t');
            if (t) *t = 0, f[k] = t + 1;
        }
        if (f[3]) {
            StatusLine *grown = realloc(status, (size_t)(nstatus + 1) * sizeof *grown);
            if (!grown) rt_fatal("cheats: out of memory");
            status = grown;
            StatusLine *l = &status[nstatus++];
            snprintf(l->key, sizeof l->key, "%s", f[0]);
            snprintf(l->content, sizeof l->content, "%s", f[1]);
            snprintf(l->kind, sizeof l->kind, "%s", f[2]);
            l->buttons = (uint32_t)strtoul(f[3], NULL, 16);
            l->note = strdup(f[4] ? f[4] : "");
        }
        i = e + 1;
    }
    free(text);
    rt_log("cheats: %s: %d cheats seen by the setup", path, nstatus);
}

static const StatusLine *status_of(const char *key) {
    for (int i = 0; i < nstatus; i++)
        if (!strcmp(status[i].key, key)) return &status[i];
    return NULL;
}

// The words and sets of a mixed cheat from its status note (tools/cheats.py mixed): "<offset>:<initial>" per word,
// then "#<n>:<value>,..." per set ("*": any value). 0 when a set was not built or the note does not parse.
static int parse_mixed(CodeCheat *cc, const char *note, uint32_t h) {
    char *copy = strdup(note);
    if (!copy) rt_fatal("cheats: out of memory");
    int ok = 1, cap = 0;
    uint64_t base = ldr_module(0)->base;
    for (char *t = copy, *next; t && *t && ok; t = next) {
        next = strchr(t, ' ');
        if (next) *next++ = 0;
        if (!*t) continue;
        char *colon = strchr(t, ':');
        if (!colon) { ok = 0; break; }
        *colon = 0;
        if (*t != '#') {   // a word: <offset>:<initial>
            if (cc->nsets) { ok = 0; break; }
            if (cc->nwords == cap) {
                cap = cap ? cap * 2 : 8;
                cc->addr = realloc(cc->addr, (size_t)cap * sizeof *cc->addr);
                cc->init = realloc(cc->init, (size_t)cap * sizeof *cc->init);
                if (!cc->addr || !cc->init) rt_fatal("cheats: out of memory");
            }
            cc->addr[cc->nwords] = base + strtoull(t, NULL, 16);
            cc->init[cc->nwords++] = (uint32_t)strtoul(colon + 1, NULL, 16);
            continue;
        }
        if (!cc->nwords) { ok = 0; break; }
        int n = cc->nsets + 1;   // a set: #<n>:<value>,<value>...
        cc->want = realloc(cc->want, (size_t)n * (size_t)cc->nwords * sizeof *cc->want);
        cc->any = realloc(cc->any, (size_t)n * (size_t)cc->nwords * sizeof *cc->any);
        cc->sets = realloc(cc->sets, (size_t)n * sizeof *cc->sets);
        if (!cc->want || !cc->any || !cc->sets) rt_fatal("cheats: out of memory");
        char *v = colon + 1;
        for (int w = 0; w < cc->nwords; w++) {
            char *end = strchr(v, ',');
            if (end) *end = 0;
            cc->any[cc->nsets * cc->nwords + w] = !strcmp(v, "*");
            cc->want[cc->nsets * cc->nwords + w] = (uint32_t)strtoul(v, NULL, 16);
            if (!end && w + 1 < cc->nwords) ok = 0;
            v = end ? end + 1 : v;
        }
        char name[48];
        snprintf(name, sizeof name, "cheat_%08x_%s", h, t + 1);
        cc->sets[cc->nsets++] = rt_patch_set(name);
        if (cc->sets[cc->nsets - 1] < 0) ok = 0;
    }
    free(copy);
    cc->shadow = malloc((size_t)(cc->nwords ? cc->nwords : 1) * sizeof *cc->shadow);
    if (!cc->shadow) rt_fatal("cheats: out of memory");
    if (cc->nwords) memcpy(cc->shadow, cc->init, (size_t)cc->nwords * sizeof *cc->shadow);
    cc->on = -1;
    return ok && cc->nwords && cc->nsets;
}

static void code_free(CodeCheat *cc) {
    free(cc->addr), free(cc->init), free(cc->shadow), free(cc->want), free(cc->any), free(cc->sets);
}

// What the setup made of each cheat of s (tools/cheats.py: the same name and content hashes). A cheat it built in
// becomes CHEAT_PATCHED and leaves the interpreter; a code cheat it did not build stays off with the reason. A mixed
// cheat stays with the interpreter (CHEAT_OK) and gets its words and sets.
static void match_status(Source *s) {
    s->code = calloc((size_t)(s->cheats.count ? s->cheats.count : 1), sizeof *s->code);
    if (!s->code) rt_fatal("cheats: out of memory");
    for (int k = 0; k < s->cheats.count; k++) {
        Cheat *c = &s->cheats.cheats[k];
        CodeCheat *cc = &s->code[k];
        cc->set = -1;
        int seen = 1;   // a name repeated in one file: the setup names it "<name>#2", "#3" ...
        for (int j = 0; j < k; j++) seen += !strcmp(s->cheats.cheats[j].name, c->name);
        char id[1100], key[9], content[9];
        int n = seen == 1 ? snprintf(id, sizeof id, "%s/%s", s->name, c->name)
                          : snprintf(id, sizeof id, "%s/%s#%d", s->name, c->name, seen);
        uint32_t h = fnv(id, (size_t)(n < (int)sizeof id ? n : (int)sizeof id - 1));
        snprintf(key, sizeof key, "%08X", h);
        memcpy(cc->key, key, sizeof cc->key);
        size_t cap = (size_t)c->nwords * 9 + 1, m = 0;
        char *words = malloc(cap);
        if (!words) rt_fatal("cheats: out of memory");
        words[0] = 0;
        for (uint32_t w = 0; w < c->nwords; w++)
            m += (size_t)snprintf(words + m, cap - m, w ? " %08X" : "%08X", c->words[w]);
        snprintf(content, sizeof content, "%08X", fnv(words, m));
        free(words);
        const StatusLine *l = status_of(key);
        int patch = l && (!strcmp(l->kind, "code") || !strcmp(l->kind, "key") || !strcmp(l->kind, "master"));
        if (l && (!strcmp(l->kind, "cave") || !strcmp(l->kind, "restore") || !strcmp(l->kind, "heading"))) {
            c->state = CHEAT_HIDDEN;
        } else if (l && !strcmp(l->kind, "unsupported") && c->state != CHEAT_OK) {
            // only for a cheat that changes code: tools/cheats.py also refuses opcodes the interpreter here runs
            c->state = CHEAT_UNSUPPORTED;
            cc->note = l->note;
        } else if (l && !strcmp(l->kind, "mixed")) {
            c->state = !strcmp(l->content, content) && parse_mixed(cc, l->note, h) ? CHEAT_OK : CHEAT_NOT_BUILT;
        } else if (patch && strcmp(l->content, content)) {
            c->state = CHEAT_NOT_BUILT;   // edited after the setup ran: its set has the old code
            if (strcmp(s->name, CHEATS_BUILTIN))
                rt_log("cheats: %s: %s was edited after the setup ran; run the setup again to build it in", s->name,
                       c->name);
        } else if (patch) {
            char set[32];
            snprintf(set, sizeof set, "cheat_%08x", h);
            cc->set = rt_patch_set(set);
            c->state = cc->set >= 0 ? CHEAT_PATCHED : CHEAT_NOT_BUILT;
            cc->buttons = !strcmp(l->kind, "key") ? l->buttons : 0;
            c->master = !strcmp(l->kind, "master");
        } else if (c->state == CHEAT_WRITES_CODE) {
            c->state = CHEAT_NOT_BUILT;   // a code cheat the setup has not seen
            if (strcmp(s->name, CHEATS_BUILTIN))   // the built-in ones lack a status only when the setup failed
                rt_log("cheats: %s: %s changes code and is not among the %d cheats the setup saw; run the setup "
                       "again to build it in", s->name, c->name, nstatus);
        }
    }
    // the combinations of this file's cheats: "<key> <key> combo 0 <member key> ..."
    for (int i = 0; i < nstatus; i++) {
        if (strcmp(status[i].kind, "combo")) continue;
        int members[16], n = 0, ok = 1;
        for (const char *t = status[i].note; *t && ok;) {
            while (*t == ' ') t++;
            if (!*t) break;
            int k = 0;
            for (; k < s->cheats.count; k++)
                if (!strncmp(s->code[k].key, t, 8) && (t[8] == ' ' || !t[8])) break;
            ok = k < s->cheats.count && n < 16;
            if (ok) members[n++] = k;
            t += strlen(t) >= 8 ? 8 : strlen(t);
        }
        if (!ok || n < 2) continue;   // another file's combination
        char set[32];
        snprintf(set, sizeof set, "cheat_%.8s", status[i].key);
        for (char *p = set; *p; p++) *p = (char)tolower((unsigned char)*p);
        int id = rt_patch_set(set);
        if (id < 0) continue;
        Combo *grown = realloc(s->combos, (size_t)(s->ncombos + 1) * sizeof *grown);
        int *m = malloc((size_t)n * sizeof *m);
        if (!grown || !m) rt_fatal("cheats: out of memory");
        memcpy(m, members, (size_t)n * sizeof *m);
        s->combos = grown;
        s->combos[s->ncombos++] = (Combo){id, n, m};
    }
}

// The patch set of each mixed cheat of s whose state its shadow holds, the others off; a cheat that is off (or all
// cheats) starts again from the game's own words.
static void apply_mixed(Source *s) {
    for (int k = 0; k < s->cheats.count; k++) {
        Cheat *c = &s->cheats.cheats[k];
        CodeCheat *cc = &s->code[k];
        if (!cc->nsets || c->state != CHEAT_OK) continue;
        int on = -1;
        if (allowed && c->enabled) {
            for (int j = 0; j < cc->nsets && on < 0; j++) {
                int match = 1;
                for (int w = 0; w < cc->nwords && match; w++)
                    match = cc->any[j * cc->nwords + w] || cc->want[j * cc->nwords + w] == cc->shadow[w];
                if (match) on = j;
            }
        } else {
            memcpy(cc->shadow, cc->init, (size_t)cc->nwords * sizeof *cc->shadow);
        }
        if (on == cc->on) continue;
        if (cc->on >= 0) rt_patch_switch(cc->sets[cc->on], 0);
        if (on >= 0) rt_patch_switch(cc->sets[on], 1);
        cc->on = on;
        rt_log("cheats: %s: %s: code state %d of %d", s->name, c->name, on + 1, cc->nsets);
    }
}

// A mixed cheat's store to one of its words goes to its shadow; 8 bytes are two words.
static int code_store(void *ctx, int cheat, uint64_t addr, uint64_t value, int n) {
    const CodeCheat *cc = &((Source *)ctx)->code[cheat];
    if (!cc->nwords || (n != 4 && n != 8)) return 0;
    int took = 0;
    for (int part = 0; part < n / 4; part++)
        for (int w = 0; w < cc->nwords; w++)
            if (cc->addr[w] == addr + 4 * (uint64_t)part) {
                cc->shadow[w] = (uint32_t)(value >> 32 * part);
                took = 1;
            }
    return took;
}

// The patch set of each patched cheat of s, on or off as the cheat is; a key cheat's set waits for its buttons.
static void apply_sets(Source *s) {
    apply_mixed(s);
    uint64_t held = keys;
    for (int k = 0; k < s->cheats.count; k++) {
        Cheat *c = &s->cheats.cheats[k];
        const CodeCheat *cc = &s->code[k];
        if (c->state != CHEAT_PATCHED || c->master) continue;
        rt_patch_switch(cc->set, allowed && c->enabled && (!cc->buttons || (held & cc->buttons) == cc->buttons));
    }
    for (int i = 0; i < s->ncombos; i++) {
        int on = allowed;
        for (int j = 0; j < s->combos[i].n && on; j++) {
            const Cheat *c = &s->cheats.cheats[s->combos[i].members[j]];
            on = c->state == CHEAT_PATCHED && c->enabled;
        }
        rt_patch_switch(s->combos[i].set, on);
    }
}

static void add_source(const char *name, const char *text, size_t n) {
    Source *grown = realloc(sources, (size_t)(nsources + 1) * sizeof *grown);
    if (!grown) rt_fatal("cheats: out of memory");
    sources = grown;
    Source *s = &sources[nsources++];
    memset(s, 0, sizeof *s);
    s->name = strdup(name);
    if (!s->name || !cheat_parse(text, n, &s->cheats)) rt_fatal("cheats: out of memory");
    if (code_end) cheat_scan_code_writes(&s->cheats, code_end);
    for (int k = 0; k < s->cheats.count; k++) {
        Cheat *c = &s->cheats.cheats[k];
        char *line = state_line(s->name, c->name);
        c->enabled = state_find(line) >= 0;
        free(line);
    }
    match_status(s);
    apply_sets(s);
    if (s->ncombos) rt_log("cheats: %s: %d combination sets for cheats that change the same instruction", s->name, s->ncombos);
    for (int k = 0; k < s->cheats.count; k++) {
        const Cheat *c = &s->cheats.cheats[k];
        if (c->state == CHEAT_PATCHED && ((allowed && c->enabled) || c->master))
            rt_log("cheats: %s: %s on (patch set %d%s)", s->name, c->name, s->code[k].set,
                   s->code[k].buttons ? ", while its buttons are held" : "");
    }
}

// The mod folder's cheat file for this build, if it has one.
static void load_mod(const char *dir, const char *mod) {
    static const char *const places[] = {"cheats", "atmosphere/contents/0100453019AA8000/cheats",
                                         "contents/0100453019AA8000/cheats", "0100453019AA8000/cheats"};
    char path[PATH_CAP];
    int at = 0;   // the first place that is a folder, as tools/cheats.py cheat_files takes it
    for (; at < 4; at++)
        if (snprintf(path, sizeof path, "%s/%s/%s", dir, mod, places[at]) < (int)sizeof path && plat_dir_exists(path))
            break;
    if (at == 4) return;
    Names files = list_sorted(path);
    int found = 0;
    for (int i = 0; i < files.n && !found; i++) {
        if (!is_this_build(files.names[i])) continue;
        found = 1;
        char file[PATH_CAP + 32];
        snprintf(file, sizeof file, "%s/%s", path, files.names[i]);
        uint64_t n = 0;
        char *text = (char *)plat_file_read(file, &n);
        if (!text) {
            rt_log("cheats: cannot read %s", file);
            break;
        }
        add_source(mod, text, (size_t)n);
        free(text);
        rt_log("cheats: %s: %d for build %s", mod, sources[nsources - 1].cheats.count, build_id);
    }
    if (!found && files.n) {
        other_builds++;
        rt_log("cheats: %s: none for build %s", mod, build_id);
    }
    names_free(&files);
}

// Under lock.
static void load_all(void) {
    for (int i = 0; i < nsources; i++) {
        for (int k = 0; k < sources[i].cheats.count; k++)
        {
            if (sources[i].cheats.cheats[k].state == CHEAT_PATCHED && !sources[i].cheats.cheats[k].master)
                rt_patch_switch(sources[i].code[k].set, 0);
            if (sources[i].code[k].on >= 0 && sources[i].code[k].nsets)
                rt_patch_switch(sources[i].code[k].sets[sources[i].code[k].on], 0);
            code_free(&sources[i].code[k]);
        }
        for (int j = 0; j < sources[i].ncombos; j++) {
            rt_patch_switch(sources[i].combos[j].set, 0);
            free(sources[i].combos[j].members);
        }
        free(sources[i].combos);
        cheat_free(&sources[i].cheats);
        free(sources[i].code);
        free(sources[i].name);
    }
    free(sources);
    sources = NULL;
    nsources = other_builds = 0;
    for (int i = 0; i < nstate; i++) free(state[i]);
    free(state);
    state = NULL;
    nstate = 0;
    state_read();
    status_read();
    if (!strcmp(build_id, BUILTIN_BUILD)) add_source(CHEATS_BUILTIN, builtin_text, sizeof builtin_text);
    const char *dir = romfs_mods_dir();
    if (!dir || !plat_dir_exists(dir)) return;
    Names names = list_sorted(dir);
    for (int i = 0; i < names.n; i++) {
        char path[PATH_CAP];
        snprintf(path, sizeof path, "%s/%s", dir, names.names[i]);
        if (plat_dir_exists(path)) load_mod(dir, names.names[i]);
    }
    names_free(&names);
}

// ---- the cheat thread
static int guest_read(void *ctx, uint64_t addr, void *out, int n) {
    (void)ctx;
    return addr < RT_ADDRESS_LIMIT && plat_mem_read(addr, out, (size_t)n);
}

// What a page must be for a cheat to write it: read-write, or frozen, which is read-write to the game (the first write
// faults, memory.c thaw_fault thaws the region and the write goes through). The kernel and host-function windows stay
// out of reach: they are the port's own and hold no game data.
static int guest_write(void *ctx, uint64_t addr, const void *in, int n) {
    (void)ctx;
    const RtGuestLayout *l = mem_layout();
    if (addr >= RT_ADDRESS_LIMIT || addr + (uint64_t)n > RT_ADDRESS_LIMIT) return 0;
    if (addr + (uint64_t)n > l->kernel.base && addr < l->kernel.base + l->kernel.size) return 0;
    if (addr + (uint64_t)n > l->hostfn.base && addr < l->hostfn.base + l->hostfn.size) return 0;
    for (uint64_t p = addr & ~0xFFFull; p < addr + (uint64_t)n; p += 0x1000) {
        uint64_t end;
        int st = plat_mem_state(p, p + 0x1000, &end);
        if (st != PLAT_PROT_RW && !(st == PLAT_PROT_READ && mem_frozen(p))) return 0;
    }
    memcpy((void *)(uintptr_t)addr, in, (size_t)n);
    return 1;
}

static void guest_log(void *ctx, int id, uint64_t value) {
    rt_log("cheats: %s: log %d = %#llx", ((Source *)ctx)->name, id, (unsigned long long)value);
}

static void cheat_thread(void *arg) {
    (void)arg;
    const RtGuestLayout *l = mem_layout();
    CheatEnv env = {.base = {ldr_module(0)->base, l->heap.base, l->alias.base, l->aslr.base, 0},
                    .read = guest_read, .write = guest_write, .log = guest_log, .code = code_store};
    for (;;) {
        plat_sleep_ms(PERIOD_MS);
        env.keys = keys;
        int on = cfg_bool("XCX_CHEATS");   // a live setting: the F1 menu's Game tab
        plat_mutex_lock(&lock);
        if (on != allowed) {
            allowed = on;
            for (int i = 0; i < nsources; i++) apply_sets(&sources[i]);
            rt_log("cheats: %s", on ? "on" : "off");
        }
        for (int i = 0; i < nsources && on; i++) {
            env.ctx = &sources[i];
            cheat_run(&sources[i].cheats, &env);
            apply_mixed(&sources[i]);
            for (int k = 0; k < sources[i].cheats.count; k++) {
                Cheat *c = &sources[i].cheats.cheats[k];
                if (!c->refused || c->refusal_logged) continue;
                c->refusal_logged = 1;
                rt_log("cheats: %s: %s writes to memory that cannot be written, skipped", sources[i].name, c->name);
            }
        }
        plat_mutex_unlock(&lock);
    }
}

void cheats_start(void) {
    if (started) return;
    started = 1;
    read_build_id();
    code_end = ldr_module(0)->data_off;   // .text and .rodata: the lifted C holds the code, and rodata is sealed
    allowed = cfg_bool("XCX_CHEATS");
    plat_mutex_lock(&lock);
    load_all();
    plat_mutex_unlock(&lock);
    rt_log("cheats: %d sources, game build %s", nsources, *build_id ? build_id : "unknown");
    if (!plat_thread_spawn(cheat_thread, NULL, "cheats", 256 << 10)) rt_log("cheats: no thread, cheats stay off");
}

void cheats_keys(uint64_t buttons) {
    if (keys == buttons) return;
    keys = buttons;
    plat_mutex_lock(&lock);   // short: a pass of the cheat thread at most
    for (int i = 0; i < nsources; i++) apply_sets(&sources[i]);
    plat_mutex_unlock(&lock);
}

int cheats_wait_for(uint64_t buttons) {
    if (!started || !allowed) return 0;
    int on = 0;
    plat_mutex_lock(&lock);
    for (int i = 0; i < nsources && !on; i++)
        for (int k = 0; k < sources[i].cheats.count && !on; k++) {
            const Cheat *c = &sources[i].cheats.cheats[k];
            uint32_t held = sources[i].code[k].buttons;   // a key cheat's set
            on = c->enabled && (c->state == CHEAT_PATCHED ? held && (held & buttons) == buttons
                                                          : c->state == CHEAT_OK && cheat_waits_for(c, buttons));
        }
    plat_mutex_unlock(&lock);
    return on;
}

int cheats_count(void) {
    int n = 0;
    for (int i = 0; i < nsources; i++) n += sources[i].cheats.count;
    return n;
}

static Cheat *cheat_at(int i, Source **owner) {
    for (int k = 0; k < nsources; i -= sources[k++].cheats.count)
        if (i < sources[k].cheats.count) {
            *owner = &sources[k];
            return &sources[k].cheats.cheats[i];
        }
    return NULL;
}

CheatRow cheats_row(int i) {
    Source *s = NULL;
    Cheat *c = cheat_at(i, &s);
    if (!c) return (CheatRow){"", "", 0, 0, CHEAT_MALFORMED, 0, 0, ""};
    const CodeCheat *cc = &s->code[c - s->cheats.cheats];
    return (CheatRow){s->name, c->name, c->enabled, c->master, c->state, c->refused, cc->buttons,
                      cc->note ? cc->note : ""};
}

void cheats_set(int i, int on) {
    Source *s = NULL;
    plat_mutex_lock(&lock);
    Cheat *c = cheat_at(i, &s);
    if (c) {
        c->enabled = on != 0;
        state_set(s->name, c->name, on);
        apply_sets(s);
        rt_log("cheats: %s: %s %s", s->name, c->name, on ? "on" : "off");
    }
    plat_mutex_unlock(&lock);
}

void cheats_reload(void) {
    if (!started) return;
    plat_mutex_lock(&lock);
    load_all();
    plat_mutex_unlock(&lock);
}

const char *cheats_build_id(void) { return build_id; }
int cheats_other_builds(void) { return other_builds; }

int cheats_active(void) {
    if (!started) return 0;
    plat_mutex_lock(&lock);
    int on = 0;
    for (int i = 0; i < nsources && allowed && !on; i++)
        for (int k = 0; k < sources[i].cheats.count && !on; k++)
            on = sources[i].cheats.cheats[k].enabled;
    plat_mutex_unlock(&lock);
    return on;
}
