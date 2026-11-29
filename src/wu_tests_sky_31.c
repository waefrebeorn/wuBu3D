#define _POSIX_C_SOURCE 200809L
/* wu_tests_sky_31 — item 16: a sky body, checked against the two laws it is built from.

   The gap list said wu3d has no sky at all, and it was right: an exterior's background was the clear colour. The
   cheapest thing to write is a gradient, and the cheapest thing to write about a gradient is "it looks like a sky".
   That is not a gate. So the two terms are asserted where they have exact answers:

     - the gradient is a function of ELEVATION ALONE, exact at both poles and symmetric in azimuth, and monotone in
       between, so its 64 azimuths at one elevation must be the same bytes;
     - the disc's coverage is a solid angle, so under uniform sampling of the hemisphere the fraction of directions
       inside a cone of half-angle t is exactly (1 - cos t) — and (1 - cos t)/2 over the whole sphere. A wrong
       angular test (a cos threshold, a dot-product cut, an aspect-ratio mistake) misses that fraction by a lot, and
       a disc that renders at all misses it by nothing.

   The pass is then checked against the function: every written pixel must equal the radiance of ITS OWN ray, to the
   byte, and the sun must land on the pixel `cam_project` says it lands on — that is the one check the ray code
   cannot pass by agreeing with itself.
*/
#include "wu_tests.h"

#define SKY_TEST_FAR 1e29f

/* Deterministic uniform directions. Fibonacci in cos(z) so the count inside a cap is the area of the cap, not a
   lattice artefact; the golden angle keeps the azimuths from lining up. One function, one flag: `hemi` maps z to
   0..1 (a hemisphere about +y) and otherwise to -1..1 (the whole sphere). Written as two functions first and
   dupcheck scored them 1.00 — the same 18 tokens twice, which is exactly what it is for. */
static V3 fib_dir(int i, int n, int hemi)
{
    float u = ((float)i + 0.5f) / (float)n;             /* uniform in cos(z) */
    float z = hemi ? u : 2.0f * u - 1.0f;
    float r = sqrtf(fmaxf(0.0f, 1.0f - z * z));
    float phi = (float)i * 2.39996323f;
    return v3(r * cosf(phi), z, r * sinf(phi));         /* +y is the cap axis */
}

static double luma(V3 c) { return 0.2126 * c.x + 0.7152 * c.y + 0.0722 * c.z; }

static int same_v3(V3 a, V3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

/* Build a frame with one box in front of the camera, so the pass has both families of pixel in one image. */
static void sky_test_scene(Frame *f, Cam *cam)
{
    Mesh m;
    mesh_init(&m);
    /* 0.6 m across, 4 m from the eye: ~400 px of a 160x120 frame, in the middle, so the sun at 11.7 deg right and
       8.5 deg up lands on open sky rather than on the box. The first attempt had the box 2 m away and it covered 7396
       px — 86 px square — which hid the disc and made "disc 0" look like a bug in the pass. */
    mk_box(&m, v3(0, 0, 0), v3(0.3f, 0.3f, 0.3f), 200, 200, 200);
    draw_mesh_deferred(f, cam, &m, m4_identity(), 1);
    mesh_free(&m);
}

void wu_test_sky_31(void)
{
    Sky s;
    sky_default(&s);

    /* ---- 1. the gradient's endpoints are exact, and it has no azimuth ---- */
    V3 zen = sky_gradient(&s, v3(0, 1, 0));
    V3 hor = sky_gradient(&s, v3(1, 0, 0));
    V3 nad = sky_gradient(&s, v3(0, -1, 0));
    CHECK(same_v3(zen, s.zenith), "sky: +y gradient is not the zenith colour (%.1f,%.1f,%.1f)",
          (double)zen.x, (double)zen.y, (double)zen.z);
    CHECK(same_v3(hor, s.horizon), "sky: the horizon gradient is not the horizon colour (%.1f,%.1f,%.1f)",
          (double)hor.x, (double)hor.y, (double)hor.z);
    CHECK(same_v3(nad, s.ground), "sky: -y gradient is not the ground colour (%.1f,%.1f,%.1f)",
          (double)nad.x, (double)nad.y, (double)nad.z);

    /* azimuth symmetry: at one elevation, 64 rotations of the same direction are the same bytes */
    int az_bad = 0;
    for (int e = 1; e <= 4; ++e) {
        float y = 0.15f * (float)e;
        float r = sqrtf(1.0f - y * y);
        V3 ref = sky_gradient(&s, v3(r, y, 0));
        for (int a = 1; a < 64; ++a) {
            float phi = TAU * (float)a / 64.0f;
            V3 d = v3(r * cosf(phi), y, r * sinf(phi));
            V3 c = sky_gradient(&s, d);
            /* the 1-level slack is the float azimuth: cos(phi) is not exactly the same number at every angle */
            if (fabsf(c.x - ref.x) > 1.0f || fabsf(c.y - ref.y) > 1.0f || fabsf(c.z - ref.z) > 1.0f) az_bad++;
        }
    }
    CHECK(az_bad == 0, "sky: %d of 252 azimuthal samples differ from the meridian — the gradient has azimuth", az_bad);

    /* the exponent law, at a point where it has an exact answer: gamma 0.5, y = 0.25 -> k = 0.5 */
    Sky sq = s;
    sq.gamma = 0.5f;
    /* a unit direction whose y is exactly 0.25: x = sqrt(1 - 0.0625). Then k = 0.25^0.5 = 0.5 exactly, so the
       result is the midpoint of horizon and zenith — an answer that does not come from re-running the module. */
    V3 d25 = v3(sqrtf(1.0f - 0.0625f), 0.25f, 0.0f);
    V3 half = sky_gradient(&sq, d25);
    V3 want = v3(0.5f * (s.horizon.x + s.zenith.x), 0.5f * (s.horizon.y + s.zenith.y),
                 0.5f * (s.horizon.z + s.zenith.z));
    CHECK(fabsf(half.x - want.x) <= 1.0f && fabsf(half.y - want.y) <= 1.0f && fabsf(half.z - want.z) <= 1.0f,
          "sky: gamma 0.5 at y=0.25 gives (%.1f,%.1f,%.1f), the midpoint is (%.1f,%.1f,%.1f)",
          (double)half.x, (double)half.y, (double)half.z, (double)want.x, (double)want.y, (double)want.z);

    /* monotone in elevation, and a real range: horizon is brighter than zenith in this sky, and the drop is large */
    int non_monotone = 0;
    double first = luma(sky_gradient(&s, v3(1, 0, 0))), prev = first, last = first;
    for (int i = 1; i <= 180; ++i) {
        float a = (float)i * (PI * 0.5f) / 180.0f;
        double l = luma(sky_gradient(&s, v3(cosf(a), sinf(a), 0)));
        if (l > prev + 0.5) non_monotone++;
        prev = l; last = l;
    }
    CHECK(non_monotone == 0, "sky: %d elevation steps brighten — the gradient is not monotone", non_monotone);
    CHECK(first - last > 40.0, "sky: the gradient spans only %.1f levels from horizon to zenith (want > 40)",
          first - last);

    /* ---- 2. the disc is a solid angle ---- */
    Sky disc = s;
    disc.sun = v3(0, 1, 0);
    disc.sun_radius = 10.0f * PI / 180.0f;
    disc.sun_soft = 0.0f;
    disc.glow = 0.0f;
    const int N = 200000;
    long in = 0;
    for (int i = 0; i < N; ++i)
        if (sky_disc_cover(&disc, fib_dir(i, N, 1)) > 0.5f) in++;
    double law = 1.0 - cos((double)disc.sun_radius);
    double got = (double)in / (double)N;
    CHECK(fabs(got - law) < 0.001,
          "sky: hemisphere disc fraction %.6f vs law (1-cos rho) %.6f — the cone is not the cone", got, law);

    Sky off = s;
    off.sun = vnorm(v3(0.5f, 1.0f, 0.0f));      /* 26.6 deg elevation: off the sampling axis */
    off.sun_radius = 6.0f * PI / 180.0f;
    off.sun_soft = 0.0f;
    off.glow = 0.0f;
    long in2 = 0;
    for (int i = 0; i < N; ++i)
        if (sky_disc_cover(&off, fib_dir(i, N, 0)) > 0.5f) in2++;
    double law2 = (1.0 - cos((double)off.sun_radius)) * 0.5;
    double got2 = (double)in2 / (double)N;
    CHECK(fabs(got2 - law2) < 0.001,
          "sky: sphere disc fraction %.6f vs law (1-cos rho)/2 %.6f — the disc is not pointing where it says",
          got2, law2);

    /* coverage climbs exactly through the rim: 0.5 AT the rim, 1 and 0 at the soft edges, monotone between */
    Sky soft = s;
    soft.sun = v3(0, 1, 0);
    soft.sun_radius = 0.05f;
    soft.sun_soft = 0.01f;
    V3 meridian = v3(sinf(0.05f), cosf(0.05f), 0.0f);        /* exactly at the rim: 0.05 rad off the axis */
    float rim = sky_disc_cover(&soft, meridian);
    CHECK(fabsf(rim - 0.5f) < 2e-3f, "sky: coverage at the rim is %.4f, expected exactly 0.5", (double)rim);
    float c_in  = sky_disc_cover(&soft, vnorm(v3(0, 1, 0)));            /* disc centre, cover 1 */
    float c_out = sky_disc_cover(&soft, vnorm(v3(sinf(0.056f), cosf(0.056f), 0)));  /* beyond radius + soft/2 */
    CHECK(c_in == 1.0f, "sky: the disc centre has coverage %.3f, expected exactly 1", (double)c_in);
    CHECK(c_out == 0.0f, "sky: a direction 0.011 rad off-axis has coverage %.3f, expected exactly 0", (double)c_out);
    int cover_rises = 0;
    float prevc = 2.0f;
    for (int i = 0; i <= 200; ++i) {
        float a = 0.040f + 0.020f * (float)i / 200.0f;    /* sweep across the rim: coverage must only fall */
        float c = sky_disc_cover(&soft, v3(sinf(a), cosf(a), 0));
        if (c > prevc + 1e-6f) cover_rises++;
        prevc = c;
    }
    CHECK(cover_rises == 0, "sky: coverage rises %d times across the rim — the ramp runs the wrong way", cover_rises);

    printf("sky: gradient exact at zenith/horizon/ground (0 diff), %d bad azimuths of 252\n", az_bad);
    printf("sky: horizon %.1f -> zenith %.1f luminance (drop %.1f levels), monotone in %d steps\n",
           first, last, first - last, 180);
    printf("sky: disc solid angle %.6f vs law %.6f over %d hemisphere dirs (|err| %.6f)\n",
           got, law, N, fabs(got - law));
    printf("sky: off-axis disc %.6f vs law %.6f over %d sphere dirs (|err| %.6f)\n",
           got2, law2, N, fabs(got2 - law2));
    printf("sky: rim coverage %.4f at the rim, %.1f at the centre, %.1f beyond radius+soft/2\n",
           (double)rim, (double)c_in, (double)c_out);

    /* ---- 3. the pass writes its own function, and only where nothing was drawn ---- */
    const int W = 160, H = 120;
    Frame f, f2;
    CHECK(frame_alloc(&f, W, H, 1) != 0, "sky: a 160x120 deferred frame allocates");
    CHECK(frame_alloc(&f2, W, H, 1) != 0, "sky: a second 160x120 deferred frame allocates");
    Cam cam = cam_make(v3(0, 0, 4), v3(0, 0, -3), 50.0f, W, H);
    sky_test_scene(&f, &cam);
    sky_test_scene(&f2, &cam);
    uint8_t *before = (uint8_t *)malloc((size_t)W * H * 3);
    memcpy(before, f.rgb, (size_t)W * H * 3);

    Sky pass = s;
    pass.sun = vnorm(v3(0.30f, 0.15f, -1.0f));  /* in frame, above the box, so both kinds of pixel are exercised */
    SkyStats st;
    int n = sky_apply(&f, &cam, &pass, &st);
    CHECK(n > 0 && (long)n + st.covered == (long)W * H,
          "sky: wrote %d px and left %ld covered, which is not %d", n, st.covered, W * H);
    CHECK(st.disc > 0, "sky: the pass wrote %ld disc pixels with the sun in frame — the disc never reaches the pass",
          st.disc);

    long bad_ray = 0;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            int i = y * W + x;
            if (f.zb[i] < SKY_TEST_FAR) continue;
            V3 c = sky_radiance(&pass, sky_ray(&cam, x, y));
            if (f.rgb[i * 3] != to8(c.x) || f.rgb[i * 3 + 1] != to8(c.y) || f.rgb[i * 3 + 2] != to8(c.z))
                bad_ray++;
        }
    CHECK(bad_ray == 0, "sky: %ld written pixels are not the radiance of their own ray", bad_ray);

    long touched_covered = 0;
    for (int i = 0; i < W * H; ++i)
        if (f.zb[i] < SKY_TEST_FAR &&
            (f.rgb[i * 3] != before[i * 3] || f.rgb[i * 3 + 1] != before[i * 3 + 1] ||
             f.rgb[i * 3 + 2] != before[i * 3 + 2]))
            touched_covered++;
    CHECK(touched_covered == 0, "sky: %ld covered pixels were rewritten — the pass drew over geometry",
          touched_covered);

    sky_apply(&f2, &cam, &pass, NULL);
    CHECK(memcmp(f.rgb, f2.rgb, (size_t)W * H * 3) == 0, "sky: two identical frames, different bytes");
    printf("sky: pass wrote %d of %d px (%ld covered untouched, %ld disc), pixels match their rays (maxdiff 0)\n",
           n, W * H, st.covered, st.disc);

    /* the sun lands where cam_project says it does: the one check that cannot pass by agreeing with itself */
    Frame f3;
    CHECK(frame_alloc(&f3, W, H, 1) != 0, "sky: the projection frame allocates");
    Sky direct = s;
    /* Off-axis on purpose: a sun exactly on the camera axis is a degenerate placement — its centroid is the frame
       centre whatever the ray code does. 11.7 deg right and 8.5 deg up puts the disc at ~(119, 41) in a 160x120
       frame, so an aspect-ratio or y-flip error moves it by tens of pixels. */
    direct.sun = vnorm(v3(0.30f, 0.15f, -1.0f));
    direct.glow = 0.0f;
    sky_apply(&f3, &cam, &direct, NULL);
    /* The inside of the disc is ONE colour, so the brightest pixel is just the first one scan order meets.
       The centre of the sun is the CENTROID of the fully covered pixels — that is a measurement of where the
       disc was drawn, and it cannot be found by agreeing with the ray code. */
    double best_l = -1.0;
    for (int i = 0; i < W * H; ++i) {
        double l = 0.2126 * f3.rgb[i * 3] + 0.7152 * f3.rgb[i * 3 + 1] + 0.0722 * f3.rgb[i * 3 + 2];
        if (l > best_l) best_l = l;
    }
    double cx_sum = 0, cy_sum = 0; long hits = 0;
    for (int i = 0; i < W * H; ++i) {
        double l = 0.2126 * f3.rgb[i * 3] + 0.7152 * f3.rgb[i * 3 + 1] + 0.0722 * f3.rgb[i * 3 + 2];
        if (l >= best_l - 1e-9) { cx_sum += i % W; cy_sum += i / W; hits++; }
    }
    CHECK(hits > 0, "sky: no disc pixels at all when the sun is on the camera axis");
    float sx = 0, sy = 0, sz = 0;
    cam_project(&cam, cam_view(&cam, vadd(cam.eye, vmul(vnorm(direct.sun), 10.0f))), &sx, &sy, &sz);
    double px = cx_sum / (double)hits, py = cy_sum / (double)hits;
    CHECK(fabs(px - (double)sx) <= 1.0 && fabs(py - (double)sy) <= 1.0,
          "sky: the disc centroid is (%.2f,%.2f), the projected sun is (%.2f,%.2f) — the rays are wrong",
          px, py, (double)sx, (double)sy);
    printf("sky: sun off-axis: %ld disc px, centroid (%.2f,%.2f), projection (%.2f,%.2f)\n",
           hits, px, py, (double)sx, (double)sy);

    /* A sky is not one colour. This reads the WRITTEN FRAME only — it cannot be passed by a ray function that agrees
       with itself, and it is the check a "clear colour" build fails outright. */
    double top = 0.0, bot = 0.0;
    long ntop = 0, nbot = 0;
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < W; ++x) {
            int i = y * W + x;
            if (f.zb[i] < SKY_TEST_FAR) continue;
            top += 0.2126 * f.rgb[i * 3] + 0.7152 * f.rgb[i * 3 + 1] + 0.0722 * f.rgb[i * 3 + 2]; ntop++;
        }
    for (int y = H - 20; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            int i = y * W + x;
            if (f.zb[i] < SKY_TEST_FAR) continue;
            bot += 0.2126 * f.rgb[i * 3] + 0.7152 * f.rgb[i * 3 + 1] + 0.0722 * f.rgb[i * 3 + 2]; nbot++;
        }
    double mt = ntop ? top / (double)ntop : 0.0, mb = nbot ? bot / (double)nbot : 0.0;
    CHECK(ntop > 0 && nbot > 0 && fabs(mt - mb) > 8.0,
          "sky: the top 20 rows mean %.1f and the bottom 20 mean %.1f — the frame has no vertical gradient", mt, mb);
    printf("sky: written frame, top-20-rows mean %.1f vs bottom-20 mean %.1f (%.1f levels of gradient)\n",
           mt, mb, fabs(mt - mb));

    /* strength is a blend, and 0 is a no-op on the bytes */
    Frame f4;
    CHECK(frame_alloc(&f4, W, H, 1) != 0, "sky: the blend frame allocates");
    sky_test_scene(&f4, &cam);
    memcpy(before, f4.rgb, (size_t)W * H * 3);
    Sky zero = pass;
    zero.strength = 0.0f;
    CHECK(sky_apply(&f4, &cam, &zero, NULL) == 0, "sky: strength 0 wrote pixels");
    CHECK(memcmp(before, f4.rgb, (size_t)W * H * 3) == 0, "sky: strength 0 changed bytes");
    Sky halfs = pass;
    halfs.strength = 0.5f;
    sky_apply(&f4, &cam, &halfs, NULL);
    long blend_bad = 0;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            int i = y * W + x;
            if (f4.zb[i] < SKY_TEST_FAR) continue;
            V3 c = sky_radiance(&halfs, sky_ray(&cam, x, y));   /* strength does not change the radiance */
            for (int k = 0; k < 3; ++k) {
                float a = (float)before[i * 3 + k];
                float b = k == 0 ? c.x : (k == 1 ? c.y : c.z);
                if (f4.rgb[i * 3 + k] != to8(a + (b - a) * 0.5f)) blend_bad++;   /* the exact midpoint */
            }
        }
    CHECK(blend_bad == 0, "sky: %ld channel values are not the exact 50%% blend", blend_bad);

    /* a frame with no depth buffer is refused, not crashed */
    Frame nodepth = f4;
    nodepth.zb = NULL;
    CHECK(sky_apply(&nodepth, &cam, &pass, NULL) == 0, "sky: a frame with no depth buffer was not refused");

    printf("sky: strength 0 is a no-op, strength 0.5 is the exact midpoint, a zb-less frame is refused\n");

    free(before);
    frame_release(&f); frame_release(&f2); frame_release(&f3); frame_release(&f4);
}
