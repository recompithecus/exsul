// The settings table runtime/cfg.c builds, printed one key per line: its xcx.ini section and, for a menu setting, its
// default, values and live flag, as cfg_meta and cfg.c's section lookup return them. Built against any cfg.c
// (-DCFG_C="path"), so two versions of the table compare through the code that reads it, not through a parse of its
// source. tests/cfg_rows_identity.py builds it for a git revision and for the working tree and compares the output.
//
//   table   every key, sorted:  KEY<tab>section<tab>default<tab>values<tab>live|restart  ("-" for none)
//   walk    the menu rows in cfg_meta_at order (the menu's Reset all and tools/cfg_probe walk them)
//   known   every key in the table's own order (cfg_each_active lists the environment's keys in it)
#include CFG_C

#include <stdarg.h>

// What cfg.c links against: nothing here loads or saves a file, sets a value or takes the lock from two threads.
void rt_log(const char *fmt, ...) { (void)fmt; }
void rt_fatal(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    exit(2);
}
void plat_mutex_lock(PlatMutex *m) { (void)m; }
void plat_mutex_unlock(PlatMutex *m) { (void)m; }
int plat_setenv(const char *name, const char *value) { (void)name, (void)value; return 0; }
int plat_file_exists(const char *path) { (void)path; return 0; }
uint8_t *plat_file_read(const char *path, uint64_t *size) { (void)path, (void)size; return NULL; }
int plat_file_write_atomic(const char *path, const void *data, size_t n) { (void)path, (void)data, (void)n; return 0; }
int64_t plat_file_size(const char *path) { (void)path; return -1; }
int plat_exe_path(char *out, size_t cap) { (void)out, (void)cap; return 0; }

static int by_name(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "table";
    size_t n = sizeof known / sizeof *known;
    if (!strcmp(what, "known")) {
        for (size_t i = 0; i < n; i++) printf("%s\n", known[i]);
        return 0;
    }
    if (!strcmp(what, "walk")) {
        for (int i = 0; cfg_meta_at(i); i++) printf("%s\n", cfg_meta_at(i)->key);
        return 0;
    }
    if (strcmp(what, "table")) {
        fprintf(stderr, "usage: cfg_rows_dump [table|walk|known]\n");
        return 1;
    }
    const char **keys = malloc(n * sizeof *keys);
    if (!keys) return 2;
    memcpy(keys, known, n * sizeof *keys);
    qsort(keys, n, sizeof *keys, by_name);
    for (size_t i = 0; i < n; i++) {
        if (i && !strcmp(keys[i], keys[i - 1])) printf("DUPLICATE %s\n", keys[i]);
        const char *sec = section_of(keys[i]);
        const CfgMeta *m = cfg_meta(keys[i]);
        printf("%s\t%s\t%s\t%s\t%s\n", keys[i], sec ? sec : "-", m ? m->def : "-", m && m->values ? m->values : "-",
               m ? (m->live ? "live" : "restart") : "-");
    }
    // a section or a row for a name outside the known list would be invisible above
    for (size_t i = 0; i < sizeof sections / sizeof *sections; i++)
        if (!is_known(sections[i].key)) printf("SECTION OF UNKNOWN %s\n", sections[i].key);
    for (int i = 0; cfg_meta_at(i); i++)
        if (!is_known(cfg_meta_at(i)->key)) printf("ROW OF UNKNOWN %s\n", cfg_meta_at(i)->key);
    free(keys);
    return 0;
}
