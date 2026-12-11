/* wu_render implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_render.h"
#include "wu_raster.h"    /* raster_tri — this unit rasterises, its header does not */
#include "wu_check.h"     /* CHECK in run_bench; the test harness reaches this unit through its .c, not its header */
#include <stdio.h>
#include <string.h>
#include <pthread.h>

#define RENDER_FAR_Z 1e30f /* depth-buffer "nothing drawn" value: inits and tests */
#define RENDER_CH 3


static int g_draw_path_warnings;

int draw_path_warnings(void) { return g_draw_path_warnings; }

/* The misuse this catches: forward shading writes rgb, and shade_pass later rewrites every covered pixel from the
   G-buffer — which the forward path never filled. The picture is black, nothing throws, and the cause is one line
   away in a file the author was not reading. A counted, reported warning is the cheapest thing that turns a silent
   failure into a visible one without aborting a half-built frame. */
/* Bench staging (values unchanged): the key-only flavour and the full flavour
   (key + fill + fog) the bench frames were restaging at five sites. */
static void bench_stage_key(Frame *f)
{
    f->lights[0] = v3(2.2f, 4.0f, 2.4f); f->lint[0] = 26.0f;
}

static void bench_stage_full(Frame *f)
{
    bench_stage_key(f);
    f->lights[1] = v3(-2.4f, 2.6f, 0.8f); f->lint[1] = 10.0f;
    f->fogd = 0.02f; f->fogh = 0.08f; f->fogc = v3(0.42f, 0.48f, 0.58f);
}

static void warn_path(const char *fn, const char *why)
{
    if (g_draw_path_warnings++ == 0)
        fprintf(stderr, "wu_render: %s called with %s — %s\n", fn,
                why, "the frame will render wrong; see docs/DEFECTS.md entry 7");
}

/* One quad loop, two endings. The forward path shades immediately (shade_tri_x writes rgb); the deferred path
   rasterises into the G-buffer and the shading pass reads it back. Everything before the final call - the world
   transform, the normal, the near-plane clip, the fan - is the same geometry work, and it was written twice: dupcheck
   measured the two bodies at Jaccard 0.85 once each had been given the same guard. The switch is loop-invariant, so
   the branch is predicted and costs one compare per triangle.
   The guard is what stops the wrong path: warn_path used to record the mismatch and then draw anyway, into a frame
   with no G-buffer, through a null pointer. A warning that does not stop the operation is decoration. */
static void mesh_quads(Frame *f, Cam *cam, Mesh *m, M4 world, int two_sided, int deferred, int unlit)
{
    for (int i = 0; i < m->n; ++i) {
        Quad q = *mesh_at(m, i);
        V3 w[4];
        for (int k = 0; k < 4; ++k) w[k] = m4_point(world, q.v[k]);
        V3 nrm = vnorm_fast(m4_dir(world, q.n));   /* per-quad: rsqrt+Newton, not sqrt+div (docs/FAST_MATH.md) */
        V3 poly[8];
        int np = clip_near_poly(cam, w, poly);
        for (int k = 1; k + 1 < np; ++k) {
            if (deferred) raster_tri(f, cam, poly[0], poly[k], poly[k + 1], nrm, q.col, q.alpha, two_sided);
            else shade_tri_x(f, cam, poly[0], poly[k], poly[k + 1], nrm, q.col, q.alpha, two_sided, unlit);
        }
    }
}

void draw_mesh_forward(Frame *f, Cam *cam, Mesh *m, M4 world, int two_sided, int unlit)
{
    if (f->deferred) { warn_path("draw_mesh_forward", "a deferred frame"); return; }
    mesh_quads(f, cam, m, world, two_sided, 0, unlit);
}

void draw_mesh_deferred(Frame *f, Cam *cam, Mesh *m, M4 world, int two_sided)
{
    if (!f->deferred) { warn_path("draw_mesh_deferred", "a forward frame"); return; }
    mesh_quads(f, cam, m, world, two_sided, 1, 0);
}

/* painted surfaces, after the deferred shading pass: face decals, signs, eyes */
void draw_unlit_pass(Frame *f, Cam *cam, Node *n)
{
    if (!n) return;
    if (n->visible && n->has_mesh && n->unlit) draw_mesh_forward(f, cam, &n->mesh, n->world, 1, 1);
    for (Node *c = n->child; c; c = c->sibling) draw_unlit_pass(f, cam, c);
}

void draw_scene(Frame *f, Cam *cam, Node *n)
{
    if (!n) return;
    if (n->visible && n->has_mesh) {
        /* unlit decals skip the G-buffer entirely: the deferred shader would light them, and a painted
           eye that goes dark when the character turns is worse than a few forward triangles. They are
           drawn in a pass AFTER shading, because shade_pass rewrites every covered pixel. */
        if (f->deferred) {
            if (!n->unlit) draw_mesh_deferred(f, cam, &n->mesh, n->world, n->two_sided);
        } else {
            draw_mesh_forward(f, cam, &n->mesh, n->world, n->two_sided, n->unlit);
        }
    }
    for (Node *c = n->child; c; c = c->sibling) draw_scene(f, cam, c);
}

int write_ppm(const char *path, Frame *f)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) return -1;
    fprintf(fp, "P6\n%d %d\n255\n", f->w, f->h);
    const size_t want = (size_t)f->w * f->h * RENDER_CH;
    const size_t got = fwrite(f->rgb, 1, want, fp);
    const int crc = fclose(fp);
    return (got == want && crc == 0) ? 0 : -1;   /* a short write used to report success: the dump looked fine and the error surfaced nowhere */
}

/* one full frame of a scene through either pipeline */
void render_scene(Frame *f, Cam *cam, Scene *s)
{
    f->fragments = 0; f->tris_culled = 0; f->tris_drawn = 0;
    if (f->deferred) {
        memset(f->alb, 0, (size_t)f->w * f->h * RENDER_CH);
        for (int i = 0; i < f->w * f->h; ++i) f->zb[i] = RENDER_FAR_Z;
    } else {
        frame_clear(f, 26, 30, 40);
    }
    draw_scene(f, cam, s->root);
    if (f->deferred) shade_pass(f, cam);
}

/* ---- multithreaded render: row bands, one per thread ------------------------------------------
   Each thread gets a shallow copy of the Frame (same pixel buffers, its own band and counters), so no
   lock is ever needed: a thread only writes rows it owns. Bands are contiguous rather than interleaved
   so each thread walks memory in order. */



void *band_worker(void *arg)
{
    BandJob *j = (BandJob *)arg;
    draw_scene(&j->f, &j->cam, j->scene->root);
    if (j->deferred && j->shade) shade_pass(&j->f, &j->cam);
    return NULL;
}

/* Persistent band pool: threads are created once (grow-only, to the widest
   nthreads ever asked for) and reused for every frame, instead of a
   pthread_create/pthread_join pair per band per frame. Research basis:
   persistent tile pools with an immutable job array outperform
   spawn-per-frame scheduling and keep output deterministic because each
   band writes only its own rows (docs/RESEARCH_FRAMERATE_CARTOON.md §4).
   The job array is filled by the submitting thread, read by workers while
   it waits, and only rewritten after `remaining` reaches zero under the
   mutex — so there is no data race, and counters are read back after the
   done signal, exactly as after pthread_join before.
   Reentrancy (render_scene_mt called from a worker, or two callers at
   once) falls back to running the bands inline on the calling thread. */
typedef struct BandPool BandPool;
typedef struct { BandPool *p; int idx; unsigned seen; } BandWorkerArg;
struct BandPool {
    pthread_t th[64];
    BandWorkerArg args[64];
    int n;
    pthread_mutex_t mu;
    pthread_cond_t cv_work, cv_done;
    BandJob *jobp; /* caller's array: workers run its bands in place, so the
                      caller's counters are the ones that move (no copy) */
    int njobs, remaining, active;
    unsigned gen;
};
static BandPool g_bands;
static pthread_once_t g_bands_once = PTHREAD_ONCE_INIT;

static void band_pool_init(void)
{
    pthread_mutex_init(&g_bands.mu, NULL);
    pthread_cond_init(&g_bands.cv_work, NULL);
    pthread_cond_init(&g_bands.cv_done, NULL);
    g_bands.n = 0;
    g_bands.gen = 0;
    g_bands.active = 0;
}

static void *band_pool_worker(void *argp)
{
    BandWorkerArg *a = (BandWorkerArg *)argp;
    BandPool *p = a->p;
    for (;;) {
        pthread_mutex_lock(&p->mu);
        while (p->gen == a->seen)
            pthread_cond_wait(&p->cv_work, &p->mu);
        a->seen = p->gen;
        if (a->idx >= p->njobs) { pthread_mutex_unlock(&p->mu); continue; }
        BandJob *j = &p->jobp[a->idx];
        pthread_mutex_unlock(&p->mu);
        band_worker(j);
        pthread_mutex_lock(&p->mu);
        if (--p->remaining == 0)
            pthread_cond_broadcast(&p->cv_done);
        pthread_mutex_unlock(&p->mu);
    }
    return NULL;
}

/* Submit njobs band jobs to the pool and return how many bands the pool
   ran (0..njobs); the caller runs any remainder inline. 0 means the pool
   is busy (reentrant/concurrent caller). Deterministic: band i always
   runs job i, in the caller's own jobs array. */
static int band_pool_submit(BandJob *jobs, int njobs)
{
    pthread_once(&g_bands_once, band_pool_init);
    BandPool *p = &g_bands;
    pthread_mutex_lock(&p->mu);
    if (p->active) { pthread_mutex_unlock(&p->mu); return 0; }
    while (p->n < njobs) {
        int i = p->n;
        p->args[i].p = p;
        p->args[i].idx = i;
        p->args[i].seen = p->gen;
        if (pthread_create(&p->th[i], NULL, band_pool_worker, &p->args[i]) != 0)
            break; /* creation failed: run what we have, caller patches the rest */
        p->n++;
    }
    int pooled = p->n < njobs ? p->n : njobs;
    if (pooled == 0) { pthread_mutex_unlock(&p->mu); return 0; }
    p->jobp = jobs;
    p->njobs = pooled;
    p->remaining = pooled;
    p->active = 1;
    p->gen++;
    pthread_cond_broadcast(&p->cv_work);
    while (p->remaining > 0)
        pthread_cond_wait(&p->cv_done, &p->mu);
    p->active = 0;
    pthread_mutex_unlock(&p->mu);
    return pooled; /* bands [pooled, njobs) are still owed by the caller */
}

void render_scene_mt(Frame *f, Cam *cam, Scene *s, int nthreads, int shade)
{
    /* Warm the fog table before any thread exists. exp_lut_init is a thread-safe CAS once-init since the
       2026-12-11 audit, so this is belt-and-braces: it also keeps the 257-entry expf build off every
       worker's first band. */
    exp_lut_init();
    if (nthreads < 1) nthreads = 1;
    if (nthreads > 64) nthreads = 64;

    if (f->deferred) {
        memset(f->alb, 0, (size_t)f->w * f->h * RENDER_CH);
        for (int i = 0; i < f->w * f->h; ++i) f->zb[i] = RENDER_FAR_Z;
    } else {
        frame_clear(f, 26, 30, 40);
    }
    f->fragments = 0; f->tris_culled = 0;

    if (nthreads == 1) {
        f->y0 = 0; f->y1 = f->h;
        draw_scene(f, cam, s->root);
        if (f->deferred && shade) { shade_pass(f, cam); draw_unlit_pass(f, cam, s->root); }
        return;
    }

    BandJob jobs[64];
    int rows = f->h / nthreads;
    for (int i = 0; i < nthreads; ++i) {
        jobs[i].f = *f;
        jobs[i].f.y0 = i * rows;
        jobs[i].f.y1 = (i == nthreads - 1) ? f->h : (i + 1) * rows;
        jobs[i].f.fragments = 0;
        jobs[i].f.tris_culled = 0;
        jobs[i].cam = *cam;
        jobs[i].scene = s;
        jobs[i].deferred = f->deferred;
        jobs[i].shade = shade;
    }
    /* Persistent pool first; inline fallback for a busy pool or any band
       the pool could not take. Counters live in jobs[] either way. */
    int pooled = band_pool_submit(jobs, nthreads);
    for (int i = pooled; i < nthreads; ++i) band_worker(&jobs[i]);
    for (int i = 0; i < nthreads; ++i) {
        f->fragments += jobs[i].f.fragments;
        f->tris_culled += jobs[i].f.tris_culled;
    }
    if (f->deferred && shade) {
        f->y0 = 0; f->y1 = f->h;
        draw_unlit_pass(f, cam, s->root);
    }
}

double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

/* a deliberately heavy scene: 40 characters' worth of primitives, so shading cost dominates */
Scene *bench_scene(void)
{
    Scene *s = (Scene *)calloc(1, sizeof(Scene));
    s->root = node_new("root", v3(0, 0, 0));
    Node *floor_node = node_new("floor", v3(0, 0, 0));
    floor_node->has_mesh = 1;
    mk_box(&floor_node->mesh, v3(0, -0.05f, -6.0f), v3(8.0f, 0.05f, 12.0f), 96, 94, 100);
    node_add(s->root, floor_node);

    unsigned seed = 12345u;
    for (int i = 0; i < 40; ++i) {
        seed = seed * 1664525u + 1013904223u;
        float x = ((float)((seed >> 8) % 1000) / 1000.0f - 0.5f) * 7.0f;
        seed = seed * 1664525u + 1013904223u;
        float z = -1.0f - (float)((seed >> 8) % 1000) / 1000.0f * 9.0f;
        char nm[32];
        snprintf(nm, sizeof(nm), "b%d", i);
        Node *n = node_new(nm, v3(x, 0.5f, z));
        n->has_mesh = 1;
        if (i % 3 == 0) mk_sphere(&n->mesh, v3(0, 0, 0), 0.45f, 14, 10, 200, 110, 90);
        else if (i % 3 == 1) mk_capsule(&n->mesh, v3(0, 0, 0), 0.22f, 0.35f, 12, 6, 120, 160, 200);
        else mk_box(&n->mesh, v3(0, 0, 0), v3(0.3f, 0.5f, 0.3f), 190, 190, 140);
        node_add(s->root, n);
    }
    scene_update(s);
    return s;
}

void run_bench(int frames, int threads)
{
    /* Same rule as the demo: the benchmark must be able to measure the engine at the size somebody is claiming.
       WU_W/WU_H, defaults to the film resolution. */
    const char *ew = getenv("WU_W"), *eh = getenv("WU_H");
    int W = ew ? atoi(ew) : 540, H = eh ? atoi(eh) : 960;
    if (W < 16) W = 540;
    if (H < 16) H = 960;
    Scene *s = bench_scene();
    Cam cam = cam_make(v3(0.2f, 1.45f, 2.8f), v3(0.0f, 0.9f, -4.0f), 44.0f, W, H);

    double t_fwd = 0.0, t_def = 0.0;
    long frag = 0;
    Frame f;
    if (!frame_alloc(&f, W, H, 0)) { printf("alloc failed\n"); return; }
    bench_stage_full(&f);
    double t0 = now_ms();
    for (int i = 0; i < frames; ++i) render_scene_mt(&f, &cam, s, threads, 1);
    t_fwd = (now_ms() - t0) / frames;
    write_ppm("/tmp/bench_fwd.ppm", &f);
    int covered_fwd = 0;
    for (int i = 0; i < W * H; ++i) covered_fwd += f.zb[i] < RENDER_FAR_Z;

    /* copy the forward image so the deferred run can be compared against it */
    uint8_t *ref = (uint8_t *)malloc((size_t)W * H * RENDER_CH);
    if (!ref) { printf("bench: reference copy allocation failed\n"); frame_release(&f); return; }
    memcpy(ref, f.rgb, (size_t)W * H * RENDER_CH);
    frame_release(&f);

    if (!frame_alloc(&f, W, H, 1)) { printf("alloc failed\n"); return; }
    bench_stage_full(&f);
    t0 = now_ms();
    for (int i = 0; i < frames; ++i) render_scene_mt(&f, &cam, s, threads, 1);
    t_def = (now_ms() - t0) / frames;
    write_ppm("/tmp/bench_def.ppm", &f);
    frag = f.fragments;

    int maxdiff = 0;
    long differing = 0;
    for (int i = 0; i < W * H * RENDER_CH; ++i) {
        int d = abs((int)ref[i] - (int)f.rgb[i]);
        if (d > maxdiff) maxdiff = d;
        if (d > 0) differing++;
    }

    /* where the deferred frame actually goes: raster (fill + depth + G-buffer) vs lighting */
    double t_raster = 0.0;
    {
        Frame g;
        if (frame_alloc(&g, W, H, 1)) {
            bench_stage_full(&g);
            double r0 = now_ms();
            for (int i = 0; i < frames; ++i) render_scene_mt(&g, &cam, s, threads, 0);
            t_raster = (now_ms() - r0) / frames;
            frame_release(&g);
        }
    }

    printf("\nbench  %dx%d, %d frames, %d prims\n", W, H, frames, 41);
    printf("  forward   %6.2f ms/frame\n", t_fwd);
    printf("  deferred  %6.2f ms/frame\n", t_def);
    printf("  speedup   %6.2fx\n", t_fwd / t_def);
    printf("  fragments %ld for %d visible px (overdraw %.2fx)\n", frag, covered_fwd,
           (double)frag / (double)(covered_fwd ? covered_fwd : 1));
    printf("  image     max channel diff %d, %ld of %d bytes differ\n", maxdiff, differing, W * H * RENDER_CH);
    printf("  culled    %ld triangles (backface / offscreen)\n", f.tris_culled);
    printf("  split     raster %.2f ms + lighting %.2f ms\n", t_raster, t_def - t_raster);

    /* thread scaling, and the harder claim: N threads must produce the SAME image as 1 */
    printf("  threads   ");
    double scale_t[9] = {0};
    uint8_t *ref_mt = (uint8_t *)malloc((size_t)W * H * RENDER_CH);
    if (!ref_mt) { printf("bench: thread-reference allocation failed\n"); free(ref); frame_release(&f); return; }
    for (int t = 1; t <= 4; t *= 2) {
        double r0 = now_ms();
        for (int i = 0; i < frames; ++i) render_scene_mt(&f, &cam, s, t, 1);
        scale_t[t] = (now_ms() - r0) / frames;
        if (t == 1) memcpy(ref_mt, f.rgb, (size_t)W * H * RENDER_CH);
        printf("%d=%.2fms  ", t, scale_t[t]);
    }
    printf("\n");
    int mt_diff = 0;
    for (int i = 0; i < W * H * RENDER_CH; ++i) {
        int d = abs((int)ref_mt[i] - (int)f.rgb[i]);
        if (d > mt_diff) mt_diff = d;
    }
    printf("  scaling   %.2fx at 2 threads, %.2fx at 4 threads\n",
           scale_t[1] / scale_t[2], scale_t[1] / scale_t[4]);
    CHECK(mt_diff == 0, "4 threads equal 1 thread, bit for bit -> max diff %d", mt_diff);
    {
        Frame a, b;
        long c1 = 0, c4 = 0;
        if (frame_alloc(&a, W, H, 1)) {
            bench_stage_key(&a);
            render_scene_mt(&a, &cam, s, 1, 0);
            c1 = a.tris_culled;
            frame_release(&a);
        }
        if (frame_alloc(&b, W, H, 1)) {
            bench_stage_key(&b);
            render_scene_mt(&b, &cam, s, 4, 0);
            c4 = b.tris_culled;
            frame_release(&b);
        }
        CHECK(c1 == c4, "metric: cull count is thread-count independent -> %ld vs %ld", c1, c4);
    }
    CHECK(scale_t[4] < scale_t[1], "4 threads are faster than 1 -> %.2f vs %.2f ms", scale_t[4], scale_t[1]);
    free(ref_mt);

    CHECK(maxdiff <= 1, "deferred equals forward -> max diff %d", maxdiff);
    CHECK(t_def < t_fwd, "deferred is faster -> %.2f vs %.2f ms", t_def, t_fwd);

    free(ref);
    frame_release(&f);
    node_free(s->root);
    free(s);
}

