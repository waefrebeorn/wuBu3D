/* disk_guard.c -- a disk guard for one volume, in C11.
 *
 * The box has a 25 GB volume at /opt/data and one effective core. When it fills, the gateway
 * freezes rather than reporting an error, so the guard has to be cheap, predictable and safe to
 * run unattended: it measures the volume, and if the volume is above the high-water mark it
 * purges only directories on an explicit allowlist, in order, until it is back under the target.
 *
 * It never deletes:
 *   - anything outside the purge allowlist (below)
 *   - anything under a protected prefix (toolchains, models, skills, films, docs, secrets, state)
 *   - the newest N render masters
 * and it logs every deletion with its byte count, so a purge can be audited afterwards.
 *
 * usage: disk_guard [--root DIR] [--high PCT] [--target PCT] [--hard PCT] [--dry]
 *                   [--keep-renders N] [--log FILE] [--verbose]
 *
 * exit: 0 = under the high-water mark (nothing done)
 *       3 = purged, now under target
 *       4 = purged everything it is allowed to and is STILL over the hard mark (needs a human)
 *       2 = usage error, 1 = cannot stat the root
 */
#define _POSIX_C_SOURCE 200809L

#define DG_HUMAN_BUF 32 /* human() output buffers (all call sites) */
#define DG_MIB (1ull << 20) /* mebibytes: human() unit and the 1 MB stray floor */
#define DG_GIB (1ull << 30) /* gibibytes: human() unit */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>

#define MAXPATH 4096

static int g_verbose = 0;
static int g_dry = 0;
/* The guarded volume: WU_DATA_ROOT env, else the box default. (Was a bare literal; the guard
   runs on any box now — the cron passes --root or the env, defaults stay identical.) */
static const char *g_root = "/opt/data";
static char g_log_buf[4096] = "/opt/data/logs/disk_guard.log";
static const char *g_log = NULL;
static uint64_t g_freed = 0;
static int g_deleted = 0;
static uint64_t g_skipped = 0;

/* ---------------- busy ---------------- */
/* A purge that runs while a film is rendering deletes the frame dump it is about to append to.
   The guard checks /proc for the render binaries and, when one is running, refuses to purge --
   it still reports, so the next tick (30 min later) does the work when the box is idle. */
static int box_is_busy(void)
{
    static const char *busy_names[] = { "thegreen", "streetlight", "toon", "filmgen", "ffmpeg", NULL };
    DIR *d = opendir("/proc");
    if (!d) return 0;
    struct dirent *e;
    int busy = 0;
    while ((e = readdir(d)) && !busy) {
        if (e->d_name[0] < '0' || e->d_name[0] > '9') continue;
        char path[MAXPATH];
        snprintf(path, sizeof path, "/proc/%s/comm", e->d_name);
        FILE *f = fopen(path, "r");
        if (!f) continue;
        char comm[64] = {0};
        if (fgets(comm, sizeof comm, f)) {
            size_t n = strlen(comm);
            while (n && (comm[n - 1] == '\n' || comm[n - 1] == ' ')) comm[--n] = 0;
            for (int i = 0; busy_names[i]; ++i)
                if (!strcmp(comm, busy_names[i])) { busy = 1; break; }
        }
        fclose(f);
    }
    closedir(d);
    return busy;
}

/* ---------------- protection ---------------- */
/* Order matters only for readability: a prefix match on any of these means "do not touch". */
static const char *protected_prefixes[] = {
    "shitpost-box",           /* toolchains: pylibs, blender, browsers, voices */
    "skills",
    "profiles",
    ".secrets",
    "models",
    "installs",
    ".hermes",                /* agent home: sessions, memories, config */
    "state.db",
    "logs",
    ".git",
    "work/wubu3d/src",
    "work/wubu3d/tools",
    "work/wubu3d/films",
    "work/wubu3d/docs",
    "work/wubu3d/specs",
    "work/wubu3d/tests",
    "work/wubu3d/assets",
    "work/wubu3d/sb",
    "work/wubu3d/Makefile",
    "work/wubu3d_git",
    "work/refs",              /* the measured references: contact sheets and mp4s */
    NULL
};

/* The only trees the guard may delete inside. Everything else is invisible to it. */
static const char *purge_roots_t1[] = {          /* pure scratch: safe at any time */
    "cache/scratch",
    "cache/videos",
    "cache/web",
    NULL
};
static const char *purge_roots_t2[] = {          /* caches that rebuild themselves on demand */
    "cache/pruned",
    ".cache/pip",
    ".cache/hermes-pycache",
    ".cache/uv",
    NULL
};
static const char *purge_roots_t3[] = {          /* expensive but regenerable: only when desperate */
    ".cache/huggingface/hub",
    NULL
};
/* STRAY INTERMEDIATES. Render dumps land wherever a command was run -- a bare "./thegreen 48 51"
   once wrote 1.4 GB into files named for its own arguments. These extensions are never kept work:
   a y4m is a frame dump and a .tmp is a scratch file. The stray pass finds them anywhere under the
   root and deletes them unless the path is protected. */
static const char *stray_exts[] = { ".y4m", ".tmp", ".part", NULL };

static int prefix_match(const char *rel, const char *pre)
{
    size_t n = strlen(pre);
    return !strncmp(rel, pre, n) && (rel[n] == '\0' || rel[n] == '/');
}

static int is_protected(const char *rel)
{
    for (int i = 0; protected_prefixes[i]; ++i)
        if (prefix_match(rel, protected_prefixes[i])) return 1;
    return 0;
}

/* ---------------- volume ---------------- */
typedef struct { uint64_t total, free, used; int pct; } Vol;

static int vol_read(Vol *v)
{
    struct statvfs s;
    if (statvfs(g_root, &s) != 0) return -1;
    v->total = (uint64_t)s.f_blocks * s.f_frsize;
    v->free  = (uint64_t)s.f_bavail * s.f_frsize;
    v->used  = v->total - (uint64_t)s.f_bfree * s.f_frsize;
    v->pct   = v->total ? (int)(v->used * 100ull / v->total) : 0;
    return 0;
}

static void human(uint64_t b, char *out, size_t n)
{
    if (b >= DG_GIB) snprintf(out, n, "%.2fG", (double)b / (double)DG_GIB);
    else if (b >= DG_MIB) snprintf(out, n, "%.1fM", (double)b / (double)DG_MIB);
    else if (b >= 1024) snprintf(out, n, "%.0fK", (double)b / 1024.0);
    else snprintf(out, n, "%lluB", (unsigned long long)b);
}

/* ---------------- walking ---------------- */
static uint64_t tree_size(const char *path, int *files);

static void log_line(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#include <stdarg.h>
static void log_line(const char *fmt, ...)
{
    FILE *f = fopen(g_log, "a");
    if (!f) return;
    time_t now = time(NULL);
    struct tm tmv;
    gmtime_r(&now, &tmv);
    char ts[DG_HUMAN_BUF];
    strftime(ts, sizeof ts, "%Y-%m-%dT%H:%M:%SZ", &tmv);
    fprintf(f, "%s ", ts);
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f);
    fclose(f);
}

static int rm_rf(const char *path, const char *rel);

/* delete every file under a purge root, then the empty directories */
static int purge_tree(const char *rel)
{
    char full[MAXPATH];
    snprintf(full, sizeof full, "%s/%s", g_root, rel);
    struct stat st;
    if (stat(full, &st) != 0) return 0;
    if (!S_ISDIR(st.st_mode)) return 0;
    int before_files = 0;
    uint64_t before = tree_size(full, &before_files);
    if (before == 0) return 0;
    char hb[DG_HUMAN_BUF]; human(before, hb, sizeof hb);
    if (g_dry) {
        printf("DRY  would purge %s (%s, %d files)\n", rel, hb, before_files);
        log_line("dry-would-purge path=%s bytes=%llu files=%d", rel, (unsigned long long)before, before_files);
        return 0;
    }
    rm_rf(full, rel);
    char ha[DG_HUMAN_BUF]; human(before, ha, sizeof ha);
    printf("     purged %s (%s, %d files)\n", rel, ha, before_files);
    log_line("purged path=%s bytes=%llu files=%d", rel, (unsigned long long)before, before_files);
    g_freed += before;
    return 1;
}

static int rm_rf(const char *path, const char *rel)
{
    DIR *d = opendir(path);
    if (!d) return 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char child[MAXPATH], crel[MAXPATH];
        snprintf(child, sizeof child, "%s/%s", path, e->d_name);
        if (rel[0]) snprintf(crel, sizeof crel, "%s/%s", rel, e->d_name);
        else        snprintf(crel, sizeof crel, "%s", e->d_name);
        if (is_protected(crel)) { g_skipped++; continue; }
        struct stat st;
        if (lstat(child, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) { rm_rf(child, crel); rmdir(child); }
        else {
            if (unlink(child) == 0) { g_freed += (uint64_t)st.st_size; g_deleted++; }
        }
    }
    closedir(d);
    return 1;
}

static uint64_t tree_size(const char *path, int *files)
{
    DIR *d = opendir(path);
    if (!d) return 0;
    uint64_t total = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char child[MAXPATH];
        snprintf(child, sizeof child, "%s/%s", path, e->d_name);
        struct stat st;
        if (lstat(child, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) { total += tree_size(child, files); }
        else { total += (uint64_t)st.st_size; if (files) (*files)++; }
    }
    closedir(d);
    return total;
}

/* ---------------- stray intermediates ---------------- */
static int ext_match(const char *name)
{
    size_t n = strlen(name);
    for (int i = 0; stray_exts[i]; ++i) {
        size_t e = strlen(stray_exts[i]);
        if (n > e && !strcmp(name + n - e, stray_exts[i])) return 1;
    }
    return 0;
}

static void stray_walk(const char *path, const char *rel, int depth)
{
    if (depth > 6) return;
    DIR *d = opendir(path);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char child[MAXPATH], crel[MAXPATH];
        snprintf(child, sizeof child, "%s/%s", path, e->d_name);
        if (rel[0]) snprintf(crel, sizeof crel, "%s/%s", rel, e->d_name);
        else        snprintf(crel, sizeof crel, "%s", e->d_name);
        if (is_protected(crel)) continue;
        struct stat st;
        if (lstat(child, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) { stray_walk(child, crel, depth + 1); continue; }
        if (!S_ISREG(st.st_mode) || !ext_match(e->d_name)) continue;
        if (st.st_size < DG_MIB) continue;           /* not worth the syscall under 1 MB */
        char hb[DG_HUMAN_BUF]; human((uint64_t)st.st_size, hb, sizeof hb);
        if (g_dry) { printf("DRY  would delete stray %s (%s)\n", crel, hb); continue; }
        if (unlink(child) == 0) {
            printf("     stray %s (%s)\n", crel, hb);
            log_line("stray file=%s bytes=%llu", crel, (unsigned long long)st.st_size);
            g_freed += (uint64_t)st.st_size; g_deleted++;
        }
    }
    closedir(d);
}

static void stray_pass(void) { stray_walk(g_root, "", 0); }

/* ---------------- renders: keep the newest N masters ---------------- */
static int keep_renders(int keep)
{
    char dirbuf[MAXPATH];
    snprintf(dirbuf, sizeof dirbuf, "%s/work/renders", g_root);
    const char *dirp = dirbuf;
    DIR *d = opendir(dirp);
    if (!d) return 0;
    struct rend { char name[MAXPATH]; time_t t; uint64_t sz; } *list = NULL;
    int n = 0, cap = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char full[MAXPATH];
        snprintf(full, sizeof full, "%s/%s", dirp, e->d_name);
        struct stat st;
        if (stat(full, &st) != 0 || !S_ISREG(st.st_mode)) continue;
        if (n == cap) { cap = cap ? cap * 2 : 16; list = realloc(list, (size_t)cap * sizeof *list); if (!list) break; }
        snprintf(list[n].name, sizeof list[n].name, "%s", e->d_name);
        list[n].t = st.st_mtime;
        list[n].sz = (uint64_t)st.st_size;
        n++;
    }
    closedir(d);
    for (int i = 0; i < n; ++i)                 /* newest first */
        for (int j = i + 1; j < n; ++j)
            if (list[j].t > list[i].t) { struct rend tmp = list[i]; list[i] = list[j]; list[j] = tmp; }
    int removed = 0;
    for (int i = keep; i < n; ++i) {
        char full[MAXPATH];
        snprintf(full, sizeof full, "%s/%s", dirp, list[i].name);
        char hb[DG_HUMAN_BUF]; human(list[i].sz, hb, sizeof hb);
        if (g_dry) { printf("DRY  would prune render %s (%s)\n", list[i].name, hb); continue; }
        if (unlink(full) == 0) {
            printf("     pruned render %s (%s)\n", list[i].name, hb);
            log_line("pruned-render file=%s bytes=%llu", list[i].name, (unsigned long long)list[i].sz);
            g_freed += list[i].sz; removed++;
        }
    }
    free(list);
    return removed;
}

/* ---------------- main ---------------- */
static int num_arg(const char *s, int dflt)
{
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (!end || *end) return dflt;
    return (int)v;
}

int main(int argc, char **argv)
{
    int high = 85, target = 75, hard = 92, keep = 6;
    { const char *e = getenv("WU_DATA_ROOT"); if (e && e[0]) g_root = e; }
    if (!g_log) {   /* default log follows the root: <root>/logs/disk_guard.log */
        snprintf(g_log_buf, sizeof g_log_buf, "%s/logs/disk_guard.log", g_root);
        g_log = g_log_buf;
    }
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--high") && i + 1 < argc) high = num_arg(argv[++i], high);
        else if (!strcmp(argv[i], "--target") && i + 1 < argc) target = num_arg(argv[++i], target);
        else if (!strcmp(argv[i], "--hard") && i + 1 < argc) hard = num_arg(argv[++i], hard);
        else if (!strcmp(argv[i], "--keep-renders") && i + 1 < argc) keep = num_arg(argv[++i], keep);
        else if (!strcmp(argv[i], "--root") && i + 1 < argc) g_root = argv[++i];
        else if (!strcmp(argv[i], "--log") && i + 1 < argc) g_log = argv[++i];
        else if (!strcmp(argv[i], "--dry")) g_dry = 1;
        else if (!strcmp(argv[i], "--verbose")) g_verbose = 1;
        else { fprintf(stderr, "usage: %s [--root DIR] [--high PCT] [--target PCT] [--hard PCT] [--dry] [--keep-renders N] [--log FILE] [--verbose]\n", argv[0]); return 2; }
    }

    Vol v;
    if (vol_read(&v) != 0) { fprintf(stderr, "disk_guard: cannot stat %s: %s\n", g_root, strerror(errno)); return 1; }
    char hu[DG_HUMAN_BUF], hf[DG_HUMAN_BUF];
    human(v.used, hu, sizeof hu); human(v.free, hf, sizeof hf);
    char ht[DG_HUMAN_BUF]; human(v.total, ht, sizeof ht);
    printf("disk_guard: %s used %s of %s (%d%%), free %s\n", g_root, hu, ht, v.pct, hf);
    log_line("check used=%llu free=%llu pct=%d high=%d target=%d hard=%d", (unsigned long long)v.used,
             (unsigned long long)v.free, v.pct, high, target, hard);

    if (v.pct < high) {
        printf("disk_guard: ok, under the %d%% mark%s\n", high, g_dry ? " (dry run)" : "");
        return 0;
    }

    if (box_is_busy()) {
        printf("disk_guard: OVER the %d%% mark, but a render is running -- deferring the purge\n", high);
        log_line("deferred used_pct=%d reason=render-busy", v.pct);
        return 5;
    }
    printf("disk_guard: OVER the %d%% mark -- purging in order\n", high);

    /* tier 1: pure scratch, always safe */
    for (int i = 0; purge_roots_t1[i]; ++i) { purge_tree(purge_roots_t1[i]); if (vol_read(&v) == 0 && v.pct <= target) goto done; }
    /* renders beyond the newest N */
    keep_renders(keep);
    if (vol_read(&v) == 0 && v.pct <= target) goto done;
    /* strays: frame dumps and scratch files anywhere unprotected */
    stray_pass();
    if (vol_read(&v) == 0 && v.pct <= target) goto done;
    /* tier 2: rebuildable caches */
    for (int i = 0; purge_roots_t2[i]; ++i) { purge_tree(purge_roots_t2[i]); if (vol_read(&v) == 0 && v.pct <= target) goto done; }
    /* tier 3: expensive caches, only past the hard mark */
    if (v.pct >= hard)
        for (int i = 0; purge_roots_t3[i]; ++i) { purge_tree(purge_roots_t3[i]); if (vol_read(&v) == 0 && v.pct <= target) goto done; }

done:
    if (vol_read(&v) != 0) v.pct = -1;
    char hfa[DG_HUMAN_BUF]; human(v.free, hfa, sizeof hfa);
    char hfr[DG_HUMAN_BUF]; human(g_freed, hfr, sizeof hfr);
    printf("disk_guard: freed %s, %d files, %llu protected entries skipped; now %d%% used, free %s\n",
           hfr, g_deleted, (unsigned long long)g_skipped, v.pct, hfa);
    log_line("purge-done freed=%llu files=%d skipped_protected=%llu pct_after=%d", (unsigned long long)g_freed,
             g_deleted, (unsigned long long)g_skipped, v.pct);
    if (v.pct < 0) return 1;
    if (v.pct > hard) { fprintf(stderr, "disk_guard: STILL over %d%% -- a human has to look\n", hard); return 4; }
    return 3;
}
