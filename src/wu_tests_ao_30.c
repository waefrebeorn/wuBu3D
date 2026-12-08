#define _POSIX_C_SOURCE 200809L
/* wu_tests_ao_30 — item 15: ambient occlusion that fires on the one case the gap list said it could not.

   The carried finding in docs/GAPS.md measured "mean brightness 1.000" for screen-space AO in a box room and
   concluded that a 90° crease is invisible to it. What was invisible was *neighbour-difference* AO: the two
   surfaces meet at the crease, so adjacent depths agree. A hemisphere oriented by the surface normal does not
   look at neighbours, it asks "does the far end of this ray end up inside geometry", and the wall beside a
   floor point is the strongest occluder it has.

   The gate is therefore not "the corner got darker". it is the closed form of the estimator itself: under
   uniform hemisphere sampling at the shell of radius r, a point at perpendicular distance d from a half-space
   is occluded with probability exactly f(d) = (1 - d/r)/2, and this holds on the wall side too (d = height
   above the floor). Measured means in four distance bands have to sit on that line, the open plane has to be
   exactly 1.000 (not "close"), and the rasterised scene has to show the same darkening on real geometry.
*/
#include "wu_f16.h"
#include "wu_tests.h"
#include <time.h>

#define AO_TEST_FAR 1e29f

/* Analytic corner: floor y = 0 and wall x = wall_x, both larger than the frame, ray-cast per pixel so the
   G-buffer is exact and the expected occlusion is a formula rather than a second renderer. */
static void ao_build_corner(Frame *f, Cam *cam, float wall_x)
{
    int w = f->w, h = f->h;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int i = y * w + x;
            float sx = (float)x + 0.5f, sy = (float)y + 0.5f;
            V3 d = vadd(vadd(vmul(cam->right, (sx - cam->cx) / cam->f),
                             vmul(cam->up, (cam->cy - sy) / cam->f)), cam->fwd);
            d = vnorm(d);
            float best = AO_TEST_FAR;
            V3 p = v3(0, 0, 0), n = v3(0, 1, 0);
            int hit = 0;
            if (d.y < -1e-6f) {                         /* floor */
                float t = -cam->eye.y / d.y;
                V3 q = vadd(cam->eye, vmul(d, t));
                if (q.x > -9.0f && q.x < 9.0f && q.z > -5.0f && q.z < 12.0f) {
                    best = t; p = q; n = v3(0, 1, 0); hit = 1;
                }
            }
            float dx = wall_x - cam->eye.x;
            if (fabsf(d.x) > 1e-6f && dx / d.x > 0.0f) { /* wall */
                float t = dx / d.x;
                V3 q = vadd(cam->eye, vmul(d, t));
                if (t < best && q.y > 0.0f && q.y < 9.0f && q.z > -5.0f && q.z < 12.0f) {
                    best = t; p = q; n = v3(-1, 0, 0); hit = 1;
                }
            }
            f->rgb[i * 3] = f->rgb[i * 3 + 1] = f->rgb[i * 3 + 2] = 200;
            if (hit) {
                f->zb[i] = vdot(vsub(p, cam->eye), cam->fwd);
                f->gwp[i * 3] = p.x; f->gwp[i * 3 + 1] = p.y; f->gwp[i * 3 + 2] = p.z;
                f->gnrm[i * 3] = wu_f16_encode(n.x); f->gnrm[i * 3 + 1] = wu_f16_encode(n.y); f->gnrm[i * 3 + 2] = wu_f16_encode(n.z);
            } else {
                f->zb[i] = 1e30f;
                f->gwp[i * 3] = f->gwp[i * 3 + 1] = f->gwp[i * 3 + 2] = 0.0f;
                f->gnrm[i * 3] = 0; f->gnrm[i * 3 + 1] = 0; f->gnrm[i * 3 + 2] = 0x3C00;
            }
        }
    }
}

/* mean measured occlusion over pixels of one family (floor/wall) whose perpendicular distance to the other
   plane lies in [lo, hi] */
static int ao_window(const Frame *f, const Cam *cam, const AoParams *p, int wall_pixels,
                     float lo, float hi, float zmin, double *mean_out, long *n_out)
{
    int w = f->w, h = f->h;
    double sum = 0.0;
    long n = 0;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int i = y * w + x;
            if (!(f->zb[i] < AO_TEST_FAR)) continue;
            int is_wall = wu_f16_decode(f->gnrm[i * 3]) < -0.5f;
            if (is_wall != wall_pixels) continue;
            if (f->gwp[i * 3 + 2] < zmin) continue;   /* the occluder has to be inside the frame to be stored */
            float d = wall_pixels ? f->gwp[i * 3 + 1] : -f->gwp[i * 3];
            if (d < lo || d > hi) continue;
            sum += (double)(1.0f - ao_pixel(f, cam, x, y, p));
            n++;
        }
    }
    *mean_out = n ? sum / (double)n : -1.0;
    *n_out = n;
    return n > 0;
}

void wu_test_ao_30(void)
{
    int w = 120, h = 90;
    Frame f;
    if (!frame_alloc(&f, w, h, 1)) { CHECK0(0, "ao: frame_alloc failed"); return; }
    Cam cam = cam_make(v3(-1.2f, 1.4f, -0.6f), v3(0.0f, 0.55f, 2.6f), 55.0f, w, h);

    /* ---- 1. the closed form holds in both directions from the crease ---- */
    {
        float r = 0.5f;
        AoParams p = {r, 1.0f, 64};
        ao_build_corner(&f, &cam, 0.0f);
        float lo[4] = {0.06f, 0.22f, 0.32f, 0.45f};
        float hi[4] = {0.14f, 0.28f, 0.38f, 0.50f};
        double worst = 0.0;
        int ok = 1;
        char line[256];
        int used = 0;
        used += snprintf(line + used, sizeof(line) - (size_t)used, "ao: floor bands d/r (measured vs law):");
        for (int k = 0; k < 4; ++k) {
            double got = 0.0; long n = 0;
            if (!ao_window(&f, &cam, &p, 0, lo[k], hi[k], -4.0f, &got, &n)) { ok = 0; continue; }
            double d = 0.5 * (double)(lo[k] + hi[k]);
            double want = (1.0 - d / (double)r) / 2.0;
            double err = fabs(got - want);
            if (err > worst) worst = err;
            if (err > 0.05) ok = 0;
            used += snprintf(line + used, sizeof(line) - (size_t)used, " %.2f:%.3f/%.3f(%ld)", d, got, want, n);
        }
        CHECK(ok && worst <= 0.05, "%s worst |err| %.3f", line, worst);

        /* the wall side: dist = height above the floor, same law. A gate that only checks the floor would pass
           a version whose hemisphere is oriented along the view axis... except this one, which is why both. */
        /* z >= 2.0: at the near end of the wall (world z ~1, the bottom rows) the shelf of floor a downward ray
           reaches is BELOW the frame, no pixel is stored there, and the estimator correctly reports "open". That
           is the one honest blind spot of a screen-space estimate — it cannot see what is off-frame — so the
           gate is the part of the wall whose occluder is on screen, and the near end is reported, not hidden. */
        double gw = 0.0; long nw = 0;
        int have = ao_window(&f, &cam, &p, 1, 0.06f, 0.14f, 2.0f, &gw, &nw);
        CHECK(have && fabs(gw - 0.40) < 0.05, "ao: wall base at h=0.10r (frame-covered part) occludes %.3f, law 0.400 (%ld px)", gw, nw);

        /* beyond the radius there is nothing to occlude with: exactly zero, not "small" */
        {
            double gfar = 0.0; long nf = 0;
            int have2 = ao_window(&f, &cam, &p, 0, r + 0.05, 8.0f, -4.0f, &gfar, &nf);
            CHECK(have2 && gfar == 0.0, "ao: floor beyond the radius is exactly open, %ld px mean %.6f", nf, gfar);
        }
    }

    /* ---- 2. an open plane is EXACTLY 1.000: the failure the gap note recorded ---- */
    {
        float r = 0.5f;
        AoParams p = {r, 1.0f, 32};
        ao_build_corner(&f, &cam, 400.0f);          /* the wall is out of reach; the floor is open */
        long covered = 0, dark = 0;
        double sum = 0.0;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                int i = y * w + x;
                if (!(f.zb[i] < AO_TEST_FAR)) continue;
                covered++;
                float m = ao_pixel(&f, &cam, x, y, &p);
                sum += (double)m;
                if (!(m == 1.0f)) dark++;
            }
        CHECK(covered > 1000 && dark == 0, "ao: open plane touched %ld px, %ld darkened (mean %.6f, want exactly 1)", covered, dark, sum / (double)covered);
#ifdef WU_AO_NO_NORMAL
        /* the control only has to make the shipped claim false; say so as its own check so the failure names it */
        CHECK(dark > 0, "ao control: the unoriented build darkened %ld open-plane px (the shipped build darkens 0)", dark);
#endif
    }

    /* ---- 3. the pass: identity at 1.0, rounding as stated, deterministic, and it refuses a forward frame ---- */
    {
        AoParams p = {0.5f, 0.8f, 32};
        ao_build_corner(&f, &cam, 0.0f);
        uint8_t *before = (uint8_t *)malloc((size_t)w * h * 3);
        memcpy(before, f.rgb, (size_t)w * h * 3);
        AoStats st;
        long covered = 0;
        for (int i = 0; i < w * h; ++i) if (f.zb[i] < AO_TEST_FAR) covered++;
        int applied = ao_pass(&f, &cam, &p, &st);
        int maxdiff = 0;
        for (int i = 0; i < w * h; ++i) {
            int m = (int)((float)before[i * 3] * ao_pixel(&f, &cam, i % w, i / w, &p) + 0.5f);
            int d = abs((int)f.rgb[i * 3] - m);
            if (d > maxdiff) maxdiff = d;
        }
        CHECK((long)applied == covered && st.darkened > 0 && maxdiff <= 0,
              "ao_pass: applied %d px of %ld covered, %ld darkened, maxdiff vs ao_pixel %d, mean occlusion %.3f",
              applied, covered, st.darkened, maxdiff, st.pixels ? st.occ_sum / (double)st.pixels : 0.0);

        Frame fw;
        if (frame_alloc(&fw, w, h, 0)) {
            for (int i = 0; i < w * h * 3; ++i) fw.rgb[i] = 180;
            int n = ao_pass(&fw, &cam, &p, NULL);
            int untouched = 1;
            for (int i = 0; i < w * h * 3; ++i) if (fw.rgb[i] != 180) untouched = 0;
            CHECK(n == 0 && untouched, "ao_pass: a forward frame is refused and left untouched (%d px)", n);
            frame_release(&fw);
        }

        /* determinism: two identically built frames give identical bytes */
        Frame d1, d2;
        if (frame_alloc(&d1, w, h, 1) && frame_alloc(&d2, w, h, 1)) {
            ao_build_corner(&d1, &cam, 0.0f);
            ao_build_corner(&d2, &cam, 0.0f);
            ao_pass(&d1, &cam, &p, NULL);
            ao_pass(&d2, &cam, &p, NULL);
            CHECK(memcmp(d1.rgb, d2.rgb, (size_t)w * h * 3) == 0, "ao: deterministic — two frames, identical bytes");
        }
        frame_release(&d1); frame_release(&d2);
        free(before);
    }

    /* ---- 4. rasterised geometry, not a synthetic buffer: the case the gap list measured ---- */
    {
        Frame s;
        if (frame_alloc(&s, 160, 120, 1)) {
            Scene sc;
            memset(&sc, 0, sizeof(sc));
            sc.root = node_new("root", v3(0, 0, 0));
            Node *floor_n = node_new("floor", v3(0, 0, 0));
            floor_n->has_mesh = 1;
            mk_box(&floor_n->mesh, v3(0, -0.05f, -2.0f), v3(4.0f, 0.05f, 4.0f), 150, 150, 150);
            node_add(sc.root, floor_n);
            Node *box = node_new("box", v3(0, 0.4f, -2.5f));
            box->has_mesh = 1;
            mk_box(&box->mesh, v3(0, 0, 0), v3(0.4f, 0.4f, 0.4f), 200, 120, 90);
            node_add(sc.root, box);
            scene_update(&sc);
            Cam scam = cam_make(v3(0.0f, 0.85f, 0.35f), v3(0.0f, 0.25f, -2.5f), 50.0f, 160, 120);
            render_scene_mt(&s, &scam, &sc, 1, 1);

            AoParams p = {0.6f, 1.0f, 32};
            long band = 0, open = 0, dark = 0;
            double bsum = 0.0, dsum = 0.0;
            int open_bad = 0;
            for (int y = 0; y < 120; ++y)
                for (int x = 0; x < 160; ++x) {
                    int i = y * 160 + x;
                    if (!(s.zb[i] < AO_TEST_FAR)) continue;
                    if (wu_f16_decode(s.gnrm[i * 3 + 1]) < 0.9f) continue;              /* floor only */
                    float px = s.gwp[i * 3], pz = s.gwp[i * 3 + 2];
                    if (fabsf(pz + 2.5f) > 0.3f) continue;               /* level with the box */
                    float d = fabsf(px) - 0.4f;                          /* distance to the box's side plane */
                    if (d < 0.0f) continue;                              /* inside the footprint */
                    float m = ao_pixel(&s, &scam, x, y, &p);
                    if (d > 0.03f && d < 0.12f) { bsum += (double)m; dsum += (double)d; band++; if (m < 1.0f) dark++; }
                    if (d > 1.2f) { open++; if (!(m == 1.0f)) open_bad++; }
                }
            double bmean = band ? bsum / (double)band : -1.0;
            CHECK(band > 5 && dark == band, "ao raster: %ld contact-band px beside the box, %ld darkened, mean %.3f (radius 0.6)", band, dark, bmean);
            CHECK(band > 5 && bmean < 0.85, "ao raster: contact band darkens to %.3f (want < 0.85, open is 1.000)", bmean);
            CHECK(open > 5 && open_bad == 0, "ao raster: %ld open-floor px beyond the radius, %d darkened (want 0)", open, open_bad);
            /* the same closed form, on a rasterised box instead of an analytic plane */
            {
                double dm = band ? dsum / (double)band : 0.0;
                double want = 1.0 - (1.0 - dm / 0.6) / 2.0;
                CHECK(band > 20 && fabs(bmean - want) < 0.06,
                      "ao raster: band mean %.3f at mean d=%.3f, law %.3f", bmean, dm, want);
            }
            frame_release(&s);
            node_free(sc.root);
        }
    }

    /* ---- 5. cost, printed so a regression is a number ---- */
    {
        int bw = 720, bh = 540;
        Frame big;
        if (frame_alloc(&big, bw, bh, 1)) {
            Cam bcam = cam_make(v3(-1.2f, 1.4f, -0.6f), v3(0.0f, 0.55f, 2.6f), 55.0f, bw, bh);
            ao_build_corner(&big, &bcam, 0.0f);
            AoParams p = {0.6f, 1.0f, 16}, p1 = {0.6f, 1.0f, 1};
            AoStats st, st1;
            double best = 1e9, best1 = 1e9;
            /* THE MINIMUM OF A TIMING RUN IS THE ESTIMATE; AN ABSOLUTE THRESHOLD IS A LOAD METER. Best-of-eight was
               already the fix for best-of-three (594..949 ns/px between runs at load 2.4 on four cores), and it was
               not enough: the same binary printed "605 passed, 1 failed" at 286.0 ms beside another build and 621/0
               alone, with nothing about the shader changed. A wall-clock threshold in a unit test fails on a busy box
               and says nothing about the shader, so the check no longer asks "is this machine fast". It asks what the
               shader can be held to in any conditions: THE SAME PASS AT TWO SAMPLE COUNTS, COSTED IN THE SAME WINDOW.
               A slow machine, a cold cache or a neighbour's build multiplies both readings, so the ratio survives
               them; a pass that silently drops samples, or that grew a fixed per-pixel cost, does not. The absolute
               ns/px stays on the line because a regression is still a number worth reading -- it is just not allowed
               to fail the suite by itself. */
            for (int k = 0; k < 8; ++k) {
                struct timespec t0, t1;
                clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t0);
                ao_pass(&big, &bcam, &p, &st);
                clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t1);
                double ms = (double)(t1.tv_sec - t0.tv_sec) * 1000.0 + (double)(t1.tv_nsec - t0.tv_nsec) / 1e6;
                if (ms < best) best = ms;
            }
            for (int k = 0; k < 8; ++k) {
                struct timespec t0, t1;
                clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t0);
                ao_pass(&big, &bcam, &p1, &st1);
                clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t1);
                double ms = (double)(t1.tv_sec - t0.tv_sec) * 1000.0 + (double)(t1.tv_nsec - t0.tv_nsec) / 1e6;
                if (ms < best1) best1 = ms;
            }
            double ns  = st.pixels  ? best  * 1e6 / (double)st.pixels  : 0.0;
            double ns1 = st1.pixels ? best1 * 1e6 / (double)st1.pixels : 0.0;
            double ratio = ns1 > 0.0 ? ns / ns1 : 0.0;
            double per = (ns - ns1) / 15.0;      /* the marginal cost of one more sample, ns/px */
            /* The band is wide because the pass is not pure sampling: the G-buffer teardown and ray setup cost the
               same at one sample and at sixteen, so the ratio lands well under 16 -- measured 4.4 idle and 4.8 with
               three spinners on four cores, per-sample 20.7 and 24.0 ns/px. Three is the floor of a pass that still
               scales with its samples; seven is a sample cost that has doubled. A pass that silently drops to one
               sample reads 1.0 and fails, which is the regression this check exists for. */
            CHECK(st.pixels > 100000 && st1.pixels == st.pixels && ratio >= 3.0 && ratio <= 7.0 && per >= 8.0,
                  "ao cost: %ld px at 16 samples %.1f ns/px, 1 sample %.1f ns/px, ratio %.1f, %.1f ns/px per sample "
                  "(8..26 would be pure sampling; mean occlusion %.3f)",
                  st.pixels, ns, ns1, ratio, per, st.occ_sum / (double)st.pixels);
            frame_release(&big);
        }
    }
    frame_release(&f);
}
