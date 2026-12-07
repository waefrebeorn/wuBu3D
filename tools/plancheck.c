/* plancheck — is every planned shot actually a shot?
 *
 * The workflow this replaces: write a plan, render five minutes of film, look at a still, find the actor behind a sign or
 * off the edge, adjust, render again. That loop is why a film with correct gates kept arriving with nobody in the frame.
 * This projects every planned mark through its own camera and prints what the frame will contain before anything is
 * rendered: the subject's horizontal centre (0.5 is centred), his height as a fraction of the frame, and whether he is in
 * front of the lens at all.
 *
 * It does not know about occlusion -- it cannot tell that a sign is in front of him -- but it catches the two failures
 * that cost the most renders: a mark that projects outside 0.18..0.82, and a size class that does not survive the lens.
 *
 * usage: plancheck <header.h> [W H]
 * exit 0 pass, 1 fail
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PC_MAXSHOTS 512 /* per-shot wall-clock table: storage and fill bound */

/* Mark-moved threshold: the walk check and both report arrows read one value. */
#define PC_MOVED_EPS 0.01f

typedef struct { float x, y, z; } V3;

static V3 v3(float x, float y, float z) { V3 v = { x, y, z }; return v; }
static V3 vsub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static float vlen(V3 a) { return sqrtf(a.x * a.x + a.y * a.y + a.z * a.z); }
static V3 vnorm(V3 a) { float l = vlen(a); if (l < 1e-6f) l = 1.0f; return v3(a.x / l, a.y / l, a.z / l); }
static V3 vcross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static float vdot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

typedef struct { V3 eye, fwd, right, up; float f, cx, cy; int w, h; } Cam;

static Cam cam_make(V3 eye, V3 target, float fov_deg, int w, int h)
{
    Cam c;
    c.eye = eye;
    c.fwd = vnorm(vsub(target, eye));
    V3 ref = v3(0, 1, 0);
    V3 r = vcross(c.fwd, ref);
    if (vlen(r) < 1e-4f) { ref = v3(0, 0, 1); r = vcross(c.fwd, ref); }
    c.right = vnorm(r);
    c.up = vnorm(vcross(c.right, c.fwd));
    c.f = 0.5f * (float)w / tanf(fov_deg * 0.5f * 3.14159265f / 180.0f);
    c.cx = w * 0.5f;
    c.cy = h * 0.5f;
    c.w = w; c.h = h;
    return c;
}

/* returns 0 if the point is behind the lens */
static int project(Cam *c, V3 p, float *sx, float *sy, float *sz)
{
    V3 d = vsub(p, c->eye);
    float z = vdot(d, c->fwd);
    if (z <= 0.05f) return 0;
    *sx = c->cx + c->f * vdot(d, c->right) / z;
    *sy = c->cy - c->f * vdot(d, c->up) / z;
    *sz = z;
    return 1;
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: plancheck <header.h> [W H]\n"); return 2; }
    int W = 270, H = 480;
    if (argc >= 4) { W = atoi(argv[2]); H = atoi(argv[3]); }

    FILE *f = fopen(argv[1], "r");
    if (!f) { fprintf(stderr, "plancheck: cannot read %s\n", argv[1]); return 2; }

    /* the size the film declares, so the check uses the real frame */
    char line[4096];
    rewind(f);
    while (fgets(line, sizeof line, f)) {
        int w = 0, h = 0;
        if (sscanf(line, "#define TOON_W %d", &w) == 1) W = w;
        if (sscanf(line, "#define TOON_H %d", &h) == 1) H = h;
    }

    rewind(f);
    /* the film's own word track, for the speech/silence test below */
    enum { MAXWORD = 4096 };
    static float wt0[MAXWORD], wt1[MAXWORD];
    int nword = 0;
    {
        int inw = 0;
        while (fgets(line, sizeof line, f)) {
            if (strstr(line, "TOON_WORD[")) { inw = 1; continue; }
            if (inw && !strncmp(line, "};", 2)) break;
            if (!inw) continue;
            double a, b2;
            if (sscanf(line, " { \"%*[^\"]\", %lf%*c, %lf", &a, &b2) == 2 && nword < MAXWORD) {
                wt0[nword] = (float)a; wt1[nword] = (float)b2; nword++;
            }
        }
    }
    /* per-shot wall clock, so a shot can be compared with what is being said under it */
    static float shot_t0[PC_MAXSHOTS], shot_t1[PC_MAXSHOTS];
    int nshot = 0;
    float tt = 0;
    rewind(f);
    {
        int ins = 0, first = 1;
        while (fgets(line, sizeof line, f)) {
            if (strstr(line, "TOON_SHOT[")) { ins = 1; first = 1; continue; }
            if (ins && !strncmp(line, "};", 2)) break;
            if (!ins) continue;
            if (first) { first = 0; continue; }
            char *comma = strchr(line, ',');
            if (!comma) continue;
            float d = (float)atof(comma + 1);
            if (d <= 0) continue;
            if (nshot < PC_MAXSHOTS) { shot_t0[nshot] = tt; tt += d; shot_t1[nshot] = tt; nshot++; }
        }
    }

    rewind(f);
    int in_table = 0, idx = 0, bad = 0, behind = 0;
    float prev_frac = 0;
    while (fgets(line, sizeof line, f)) {
        if (strstr(line, "TOON_SHOT[")) { in_table = 1; continue; }
        if (in_table && !strncmp(line, "};", 2)) break;
        if (!in_table || !strchr(line, '{')) continue;
        double v[40];
        int nv = 0;
        for (const char *q = line; *q && nv < 40; ) {
            if (*q == '"') { ++q; while (*q && *q != '"') ++q; if (*q) ++q; continue; }
            if ((*q >= '0' && *q <= '9') || *q == '-' || (*q == '.' && q[1] >= '0' && q[1] <= '9')) {
                char *end = NULL; double d = strtod(q, &end);
                if (end == q) { ++q; continue; }
                v[nv++] = d; q = end; continue;
            }
            ++q;
        }
        if (nv < 14) continue;
        int set = (int)v[0];
        V3 eye = v3((float)v[2], (float)v[3], (float)v[4]);
        V3 look = v3((float)v[5], (float)v[6], (float)v[7]);
        float ax = (float)v[9], az = (float)v[10];
        float bx = (float)v[11], bz = (float)v[12];
        float want = (float)v[nv - 1];
        int insert = want < 0.0f;
        float stand_y = (set == 5 || set == 6 || set == 8) ? 0.226f : 0.034f;

        Cam c = cam_make(eye, look, 40.0f, W, H);
        float sx0, sy0, sz0, sx1, sy1, sz1;
        int ok0 = project(&c, v3(ax, stand_y, az), &sx0, &sy0, &sz0);
        int ok1 = project(&c, v3(ax, stand_y + 1.92f, az), &sx1, &sy1, &sz1);
        float xf = ok0 ? sx0 / (float)W : -1.0f;
        float frac = (ok0 && ok1) ? (sy0 - sy1) / (float)H : 0.0f;

        /* the walk's far end is checked too: a shot that starts framed and ends with him outside the lens is not a shot */
        float xf2 = xf, frac2 = frac;
        int moved = fabsf(bx - ax) > PC_MOVED_EPS || fabsf(bz - az) > PC_MOVED_EPS;
        if (moved) {
            float ux, uy, uz, vx, vy, vz2;
            if (project(&c, v3(bx, stand_y, bz), &ux, &uy, &uz) && project(&c, v3(bx, stand_y + 1.92f, bz), &vx, &vy, &vz2)) {
                xf2 = ux / (float)W;
                frac2 = (uy - vy) / (float)H;
            } else { xf2 = -1.0f; }
        }

        if (insert) {
            printf("shot %2d  INSERT   aim (%.2f %.2f %.2f) from %.2f m\n", idx, look.x, look.y, look.z, sz0);
            idx++;
            continue;
        }

        /* A CUTAWAY IS NOT ABOUT THE ACTOR. An insert aims the lens at the object, and the previous
           shot's mark is still in the row so the story position survives the cut; projecting the
           actor then reports "behind the lens" for a frame that is correct by design. If the look
           point is more than 1.5 m from the mark, this shot photographs something else -- say so
           and test nothing else about the actor. */
        float ldx = look.x - ax, ldz = look.z - az;
        if (sqrtf(ldx * ldx + ldz * ldz) > 1.5f) {
            printf("shot %2d  cutaway (lens on the object)\n", idx);
            continue;
        }
        int off = (xf < 0.18f || xf > 0.82f);
        int off2 = (xf2 < 0.10f || xf2 > 0.90f);
        int small = frac < 0.30f;
        int huge = frac > 1.35f;
        if (!ok0) behind++;
        if (off || off2 || small || huge || !ok0) {
            printf("shot %2d  x %.2f", idx, xf);
            if (moved) printf(" -> %.2f", xf2);
            printf("  frac %.2f", frac);
            if (moved) printf(" -> %.2f", frac2);
            if (!ok0) printf("  BEHIND THE LENS");
            if (off || off2) printf("  OFF CENTRE");
            if (small) printf("  TOO SMALL");
            if (huge) printf("  TOO TIGHT");
            printf("\n");
            bad++;
        } else {
            /* does anything get said while this shot is on screen? a portrait held through a silence is dead air */
            float said = 0.0f;
            if (idx < nshot) {
                for (int k = 0; k < nword; ++k) {
                    float a = wt0[k] > shot_t0[idx] ? wt0[k] : shot_t0[idx];
                    float b2 = wt1[k] < shot_t1[idx] ? wt1[k] : shot_t1[idx];
                    if (b2 > a) said += b2 - a;
                }
            }
            float span = (idx < nshot) ? shot_t1[idx] - shot_t0[idx] : 0.0f;
            /* a silence is not automatically dead air: if he walks through it, something is happening. A HELD portrait
               over a pause is the failure -- nothing said, nothing done, the camera still parked on a face. */
            int moving = (fabsf(bx - ax) > 0.02f || fabsf(bz - az) > 0.02f);
            int dead = (span > 0.6f && said < 0.15f && !moving);
            printf("shot %2d  x %.2f  frac %.2f  speech %.2f/%.2f  %s\n", idx, xf, frac, said, span,
                   dead ? "DEAD AIR" : (moving ? "moves" : "ok"));
            if (dead) bad++;
        }
        prev_frac = frac;
        idx++;
    }
    (void)prev_frac;
    fclose(f);
    printf("plancheck: %d shots, %d bad%s\n", idx, bad, behind ? " (some behind the lens)" : "");
    return bad ? 1 : 0;
}
