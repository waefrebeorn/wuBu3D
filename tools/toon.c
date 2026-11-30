/* toon.c — the cartoon host.

film_cut renders a film whose content is one set, one camera and one character. A cartoon needs
three things it cannot express: more than one character in a shot, choreography the shot list can
name (point, shrug, walk, talk), and mouths that open on the actual syllables of the voice track.

So this host owns the staging: every shot carries where each actor stands, where it walks to, what
it is doing, and who is speaking. The edit itself — durations, captions, cue track — is still the
engine's WuFilm, because two copies of the schedule is the bug this tree keeps deleting.

The mouth is not a shader trick. The body carries eyes only (CastLook.face == 2) and the mouth is a
separate box, scaled in y by the RMS envelope of the line it is speaking, sampled at 60 Hz from the
real TTS wav by the Python that generated this script. A mouth that never closes or never opens is
the failure mode; the envelope is measured, so it does both.
*/
#include "../src/wu_render.h"
#include "../src/wu_film.h"
#include "../src/wu_light.h"
#include "../src/wu_frame.h"
#include "../src/wu_camera.h"
#include "../src/wu_mesh.h"
#include "../src/wu_math.h"
#include "../src/wu_glow.h"
#include "../src/wu_y4m.h"
#include "../src/wu_shadow.h"
#include "../src/wu_text.h"
#include "../src/wu_text.h"
#include "film_light.h"
#include "film_post.h"
#include "film_finish.h"
#include "film_sets.h"
#include "film_cast.h"
/* The host is one file; the film is a generated header. `make short` compiles the same host against another
   script, which is the whole point of keeping the edit out of the renderer. */
#ifndef TOON_SCRIPT_FILE
#define TOON_SCRIPT_FILE "toon_script.h"
#endif
#include TOON_SCRIPT_FILE

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef TOON_FPS
#define TOON_FPS 30
#endif
#define FPS TOON_FPS

typedef struct {
    FilmCast *c;
    Mesh      mouth;
    float     s;          /* the scale the body was built at */
    int       arm_l, arm_r, head, spine, leg_l, leg_r;
} Actor;

/* Classify the auto-rig's joints once. The rig is generated, not authored, so the roles are inferred
   from rest geometry: arms live at torso height away from the spine, legs below the hips, the head is
   the highest joint. Any joint that fits nothing is simply never driven. */
static void classify(Actor *a)
{
    int n = cast_joint_count(a->c);
    float best_y = -1.0f;
    if (a->spine < 0) {
        int nz = cast_joint_count(a->c);
        for (int i = 0; i < nz; ++i) {
            const char *nm = cast_joint_name(a->c, i);
            if (nm && (strcmp(nm, "UpperTorso") == 0 || strcmp(nm, "Spine") == 0)) { a->spine = i; break; }
        }
    }
    for (int i = 0; i < n; ++i) {
        V3 r; int p;
        if (!cast_joint_rest(a->c, i, &r, &p)) continue;
        float y = r.y / (a->s > 0 ? a->s : 1.0f);
        float x = r.x / (a->s > 0 ? a->s : 1.0f);
        if (y > best_y) { best_y = y; a->head = i; }
        if (y > 0.85f && y < 1.40f) {
            if (x < -0.28f) a->arm_l = i;
            else if (x > 0.28f) a->arm_r = i;
            else a->spine = i;
        }
        if (y > 0.05f && y < 0.80f) {
            if (x < -0.05f) a->leg_l = i;
            else if (x > 0.05f) a->leg_r = i;
        }
    }
}

static Actor *actor_new(const CastLook *look, float scale)
{
    Actor *a = calloc(1, sizeof *a);
    if (!a) return NULL;
    a->c = cast_new_look(v3(0, 0, 0), scale, look);
    if (!a->c) { free(a); return NULL; }
    a->s = cast_scale(a->c);
    classify(a);
    /* one mouth, authored at the origin with a half-height of 0.05 m; the pose scales it. */
    mesh_init(&a->mouth);
    mk_box(&a->mouth, v3(0, 0, 0), v3(0.044f * a->s, 0.050f, 0.012f * a->s), 60, 36, 40);
    return a;
}

/* Poses. Every one of them is a function of time so nothing in the film is a still that got held. */
enum { P_STAND = 0, P_TALK, P_POINT, P_SHRUG, P_WALK, P_LEAN, P_LISTEN };

static void pose_actor(Actor *a, int pose, float t, float env)
{
    float s = a->s;
    cast_pose_clear(a->c);
    float sway = sinf(t * 1.7f);
    float breathe = 0.018f * sinf(t * 1.1f);
    if (pose == P_TALK) {
        /* the mouth is separate; the body answers to the same envelope so the line reads as effort */
        float bob = 0.045f * sinf(t * 3.1f) * (0.4f + env);
        cast_joint_rotate(a->c, a->spine, breathe, -0.02f - bob * 0.5f);
        cast_joint_rotate(a->c, a->head, 0.03f * sway, 0.06f * env - bob);
        cast_joint_rotate(a->c, a->arm_l, 0.08f * sway, -0.16f - 0.10f * env);
        cast_joint_rotate(a->c, a->arm_r, -0.08f * sway, -0.30f - 0.22f * env);
        cast_joint_rotate(a->c, a->leg_l, 0.02f * sway, 0);
        cast_joint_rotate(a->c, a->leg_r, -0.02f * sway, 0);
    } else if (pose == P_POINT) {
        /* the right arm comes up and across at the other character: yaw across, pitch up */
        float k = 0.55f + 0.45f * sinf(t * 1.4f);
        cast_joint_rotate(a->c, a->spine, 0.05f, -0.03f);
        cast_joint_rotate(a->c, a->head, 0.05f, 0.02f);
        cast_joint_rotate(a->c, a->arm_l, 0.06f * sway, -0.10f);
        /* pitch carries the gesture: a hanging arm rotated about the vertical is a twist, and a twist is invisible
           at 540x960 — the point read as standing still until this went to 1.30 rad of pitch. */
        cast_joint_rotate(a->c, a->arm_r, -0.22f * k, -1.30f * k);
        cast_joint_rotate(a->c, a->leg_l, 0.01f, 0);
        cast_joint_rotate(a->c, a->leg_r, -0.01f, 0);
    } else if (pose == P_SHRUG) {
        float k = 0.6f + 0.4f * sinf(t * 1.1f);
        cast_joint_rotate(a->c, a->spine, breathe, -0.05f * k);
        cast_joint_rotate(a->c, a->head, 0.0f, 0.12f * k);
        cast_joint_rotate(a->c, a->arm_l, 0.20f * k, -0.85f * k);
        cast_joint_rotate(a->c, a->arm_r, -0.20f * k, -0.85f * k);
    } else if (pose == P_WALK) {
        float ph = t * 5.6f;
        cast_joint_rotate(a->c, a->leg_l, 0.55f * sinf(ph), 0);
        cast_joint_rotate(a->c, a->leg_r, -0.55f * sinf(ph), 0);
        cast_joint_rotate(a->c, a->arm_l, -0.40f * sinf(ph), -0.10f);
        cast_joint_rotate(a->c, a->arm_r, 0.40f * sinf(ph), -0.10f);
        cast_joint_rotate(a->c, a->spine, 0.03f * sinf(ph * 2.0f), -0.03f);
        cast_joint_rotate(a->c, a->head, 0.02f * sinf(ph), 0.02f);
    } else if (pose == P_LEAN) {
        /* leaning back away from the other one — the whole torso, which the spine joint carries */
        cast_joint_rotate(a->c, a->spine, 0.02f * sway, 0.20f);
        cast_joint_rotate(a->c, a->head, 0.02f * sway, -0.10f);
        cast_joint_rotate(a->c, a->arm_l, 0.12f, -0.05f);
        cast_joint_rotate(a->c, a->arm_r, -0.12f, -0.05f);
    } else if (pose == P_LISTEN) {
        cast_joint_rotate(a->c, a->spine, breathe * 0.5f, -0.02f);
        cast_joint_rotate(a->c, a->head, 0.06f * sway, 0.05f);
        cast_joint_rotate(a->c, a->arm_l, 0.03f * sway, -0.03f);
        cast_joint_rotate(a->c, a->arm_r, -0.03f * sway, -0.03f);
    } else {
        cast_joint_rotate(a->c, a->spine, breathe, -0.01f);
        cast_joint_rotate(a->c, a->head, 0.05f * sway, 0.01f);
        cast_joint_rotate(a->c, a->arm_l, 0.12f * sway, -0.06f);
        cast_joint_rotate(a->c, a->arm_r, -0.12f * sway, -0.06f);
    }
    (void)s;
    cast_apply_pose(a->c);
    if (getenv("WU_DUMP_POSE"))
        fprintf(stderr, "pose=%d t=%.3f arm_l=%d arm_r=%d spine=%d head=%d\n",
                pose, t, a->arm_l, a->arm_r, a->spine, a->head);
}

/* draw the body, then the mouth in the same world transform. The mouth rides the head joint so a
   tilted head does not leave its mouth behind. */
static void actor_draw(Actor *a, Frame *fr, Cam *cam, V3 pos, float yaw, float open)
{
    cast_draw_at(a->c, fr, cam, pos, yaw);
    /* The mouth is placed from the BODY GEOMETRY, not from the rig: the auto-rig puts its head joint at
       (0.00, 1.61, 0.11), 11 cm behind the face, and anchoring the mouth there floated it in front of the
       chin. The head box is authored at 1.52 with a half extent of 0.18, so the mouth lives at 1.462 on
       z = 0.19 — the numbers the face is actually built from. */
    /* the jaw has to stop at the chin: 0.030 + 0.050 put the open mouth below the head box, which reads as a
       hole in the neck. 0.026 + 0.034 keeps the lowest edge at 1.338 against a chin at 1.340. */
    /* Anchored to the head film_cast now builds: 4 studs of torso/legs up (4 x 0.34), a head half-height of 0.30, and
       the mouth sits 0.44 of a head below its centre on a front face at z = 0.17. The old 1.452 / 0.205 belonged to a
       head that no longer exists and put the animated mouth at hip height. */
    float hh = 0.022f + 0.030f * open;
    V3 local = v3(0.0f, (1.36f + 0.30f - 0.132f) * a->s - hh, 0.181f * a->s);
    M4 base = m4_trs(pos, yaw, 1.0f);
    V3 w = m4_point(base, local);
    M4 m = m4_trs(w, yaw, 1.0f);
    m.m[5] = hh / 0.05f;
    draw_mesh_deferred(fr, cam, &a->mouth, m, 0);
}


/* ---- HUD -----------------------------------------------------------------------------------------

   The reference films carry two devices that are not scenery and not captions: a name tag pinned over a
   character's head, and a system panel floating in the world. Both are screen-space type with a plate
   behind it, drawn after the tonemap like the captions are, and both are tiny buffers of pixels — a
   renderer this shape does not need a UI framework to put a nametag over a head. */

static uint8_t hudbuf[512 * 256 * 3];

static void blit(Frame *f, const uint8_t *src, int sw, int sh, int x0, int y0)
{
    for (int y = 0; y < sh; ++y) {
        int dy = y0 + y;
        if (dy < 0 || dy >= f->h) continue;
        for (int x = 0; x < sw; ++x) {
            int dx = x0 + x;
            if (dx < 0 || dx >= f->w) continue;
            const uint8_t *s3 = src + ((size_t)y * sw + x) * 3;
            uint8_t *d3 = f->rgb + ((size_t)dy * f->w + dx) * 3;
            d3[0] = s3[0]; d3[1] = s3[1]; d3[2] = s3[2];
        }
    }
}

static void fill(uint8_t *buf, int w, int h, int r, int g, int b)
{
    for (int i = 0; i < w * h; ++i) { buf[i * 3] = (uint8_t)r; buf[i * 3 + 1] = (uint8_t)g; buf[i * 3 + 2] = (uint8_t)b; }
}

/* a nametag: dark plate, white type, one accent rule under it */
static void draw_tag(Frame *f, const char *s, int cx, int cy, int accent)
{
    if (!s || !s[0]) return;
    const int W2 = 300, H2 = 56;
    if (cx - W2 / 2 < 0 || cx + W2 / 2 > f->w) return;   /* a tag cut by the frame edge reads as a mistake */
    fill(hudbuf, W2, H2, 16, 17, 21);
    for (int x = 0; x < W2; ++x) {              /* border */
        for (int y = 0; y < 2; ++y) {
            hudbuf[((size_t)y * W2 + x) * 3 + accent] = 190;
            hudbuf[((size_t)(H2 - 1 - y) * W2 + x) * 3 + accent] = 190;
        }
    }
    const uint8_t white[3] = { 246, 248, 250 }, dark[3] = { 10, 10, 12 };
    text_face_to_buffer(hudbuf, W2, H2, s, 0.16f, 30.0f, white, dark, 2);
    blit(f, hudbuf, W2, H2, cx - W2 / 2, cy - H2 / 2);
}

/* the system panel: green terminal type on near-black, with the three lines the reference uses */
static void draw_panel(Frame *f, const char *line1, const char *line2, const char *line3, int hot)
{
    const int W2 = 330, H2 = 132;
    fill(hudbuf, W2, H2, 8, 12, 10);
    for (int x = 0; x < W2; ++x)
        for (int y = 0; y < 2; ++y) {
            uint8_t *p = hudbuf + ((size_t)y * W2 + x) * 3;
            uint8_t *q = hudbuf + ((size_t)(H2 - 1 - y) * W2 + x) * 3;
            p[0] = q[0] = hot ? 220 : 90; p[1] = q[1] = hot ? 60 : 220; p[2] = q[2] = hot ? 60 : 120;
        }
    const uint8_t green[3] = { 120, 255, 150 }, red[3] = { 255, 120, 110 }, dark[3] = { 0, 0, 0 };
    const uint8_t *c = hot ? red : green;
    if (line1) text_face_to_buffer(hudbuf, W2, H2, line1, 0.10f, 22.0f, c, dark, 1);
    if (line2) text_face_to_buffer(hudbuf, W2, H2, line2, 0.40f, 22.0f, c, dark, 1);
    if (line3) text_face_to_buffer(hudbuf, W2, H2, line3, 0.70f, 22.0f, c, dark, 1);
    /* 0.04, not 0.11: at 176 px tall and starting an eleventh of the way down, the plate sat on the presenter's
       head in every panel shot. Smaller and higher clears a head that is centred. */
    blit(f, hudbuf, W2, H2, (f->w - W2) / 2, (int)(f->h * 0.04f));
}

/* the glitch: bands of rows shifted sideways, plus a channel split, for a handful of frames */
static void glitch(Frame *f, unsigned seed)
{
    for (int y = 0; y < f->h; ++y) {
        unsigned h = (unsigned)(y >> 2) * 2654435761u + seed * 2246822519u;
        if (((h >> 27) & 31) != 0) continue;         /* ~3% of the bands move: a tear, not a broken frame */
        int dx = (int)((h >> 13) & 15) - 8;
        if (!dx) continue;
        uint8_t *row = f->rgb + (size_t)y * (size_t)f->w * 3;
        for (int x = 0; x < f->w; ++x) {
            int sx = x + dx;
            if (sx < 0) sx = 0;
            if (sx >= f->w) sx = f->w - 1;
            row[x * 3] = row[sx * 3];
            row[x * 3 + 1] = row[sx * 3 + 1];
            row[x * 3 + 2] = row[sx * 3 + 2];
        }
        /* channel split on the same band */
        if (((h >> 21) & 7) == 0)
            for (int x = 1; x < f->w - 1; ++x) row[x * 3] = row[(x + 2) * 3];
    }
}

static float env_at(const ToonShot *sh, float local)
{
    if (sh->line < 0 || sh->line >= TOON_ENV_N) return 0.0f;
    float u = local - sh->line_t0;
    if (u < 0.0f) return 0.0f;
    const ToonEnvSpan *sp = &TOON_ENV_SPAN[sh->line];
    int k = (int)(u * (float)TOON_ENV_RATE);
    if (k < 0 || k >= sp->n) return 0.0f;
    return TOON_ENV[sp->off + k];
}

/* fade from black in and to black out: a cartoon that cuts from a black frame to a lit one at 30 fps
   reads as a dropout, not as an opening. */
static void fade(Frame *f, float k)
{
    if (k >= 0.999f) return;
    if (k < 0.0f) k = 0.0f;
    size_t n = (size_t)f->w * f->h * 3;
    for (size_t i = 0; i < n; ++i) f->rgb[i] = (uint8_t)((float)f->rgb[i] * k);
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "toon.y4m";
    const char *wav = argc > 2 ? argv[2] : "toon_cues.wav";
    /* --from=k --to=k renders a frame range: checking one still per shot is how a shot list is judged,
       and re-rendering 47 s for one bad camera is how an afternoon disappears. */
    int k0 = 0, k1 = -1;
    for (int i = 3; i < argc; ++i) {
        if (!strncmp(argv[i], "--from=", 7)) k0 = atoi(argv[i] + 7);
        else if (!strncmp(argv[i], "--to=", 5)) k1 = atoi(argv[i] + 5);
    }

    const int W = TOON_W, H = TOON_H;
    WuFilm *fl = film_new(TOON_SHOT_N + 4, (float)FPS);
    if (!fl) { printf("toon: no film\n"); return 1; }
    for (int i = 0; i < TOON_SHOT_N; ++i) {
        const ToonShot *ts = &TOON_SHOT[i];
        FilmShot s;
        memset(&s, 0, sizeof s);
        s.set = ts->set;
        s.cam[0] = ts->cam[0]; s.cam[1] = ts->cam[1]; s.cam[2] = ts->cam[2];
        s.look[0] = ts->look[0]; s.look[1] = ts->look[1]; s.look[2] = ts->look[2];
        s.fov_deg = ts->fov;
        s.cue = WU_CUE_NONE; s.cue_gain = 0.0f;
        s.light.strength = ts->light_strength;
        s.light.dist = ts->light_dist;
        if (film_add(fl, ts->dur, 1, &s) < 0) { printf("toon: shot %d rejected\n", i); return 1; }
    }
    for (int i = 0; i < TOON_CAPTION_N; ++i)
        film_caption(fl, TOON_CAPTION[i].text, TOON_CAPTION[i].t0, TOON_CAPTION[i].t1 - TOON_CAPTION[i].t0);

    const float total = film_duration(fl);
    const int frames = (int)(total * FPS + 0.5f);
    printf("toon: %d shots, %.2f s, %d frames at %dx%d/%d fps\n", film_count(fl), (double)total, frames, W, H, FPS);

    Frame f;
    if (!frame_alloc(&f, W, H, 1)) { printf("toon: no frame\n"); return 1; }
    Y4mWriter yw;
    if (!y4m_open(&yw, out, W, H, FPS, 1)) { printf("toon: cannot open %s\n", out); return 1; }
    FilmSets *sets = film_sets_new();
    if (!sets) { printf("toon: no set\n"); return 1; }
    float glow_gain[3] = { 1.5f, 0.95f, 0.92f };
    float *lin = malloc((size_t)W * H * 3 * sizeof(float));
    if (!lin) return 1;

    CastLook james, wubu;
    cast_look_default(&james);
    james.face = 2;
#ifdef TOON_MOOD
    james.mood = TOON_MOOD;               /* per-film emotional register: 1 sad, 2 angry, 3 worried */
#endif
    james.pattern = 1;                    /* checked cloth: the references all wear printed fabric */                       /* the mouth is the animator's */
    james.shirt[0] = 44; james.shirt[1] = 116; james.shirt[2] = 126;   /* teal: the room's walls are pale violet */

    /* WUBU, the agent: aluminium body, a flat cap of a head-top, no hair mass. Identity beyond colour is
       height (1.06) and the cap, because a recolour is not a character. */
    wubu.shirt[0] = 118; wubu.shirt[1] = 126; wubu.shirt[2] = 140;
    wubu.pants[0] = 60;  wubu.pants[1] = 64;  wubu.pants[2] = 74;
    wubu.hair[0] = 30;   wubu.hair[1] = 32;   wubu.hair[2] = 38;
    wubu.skin[0] = 214;  wubu.skin[1] = 218;  wubu.skin[2] = 224;
    wubu.hair_style = 2; wubu.face = 2;

    Actor *A = actor_new(&james, 1.0f);
    Actor *B = actor_new(&wubu, 1.06f);
    if (!A || !B) { printf("toon: no cast\n"); return 1; }

    WuRig *rig = rig_new(4);
    double t0 = now_ms();
    int drawn = 0;

    if (k1 < 0 || k1 >= frames) k1 = frames - 1;
    for (int k = k0; k <= k1; ++k) {
        float t = (float)k / (float)FPS;
        FilmFrame fr = film_at(fl, t);
        if (fr.shot < 0) break;
        const ToonShot *sh = &TOON_SHOT[fr.shot];
        FilmShot fs;
        if (!film_shot(fl, fr.shot, &fs)) break;

        float u = fr.local / (sh->dur > 0 ? sh->dur : 1.0f);
        /* a slow push-in inside every shot: 4% over its length, so no shot is a lock-off */
        float cam[3] = { sh->cam[0], sh->cam[1], sh->cam[2] };
        cam[0] += (sh->look[0] - sh->cam[0]) * 0.04f * u;
        cam[1] += (sh->look[1] - sh->cam[1]) * 0.04f * u;
        cam[2] += (sh->look[2] - sh->cam[2]) * 0.04f * u;
        Cam c = cam_make(v3(cam[0], cam[1], cam[2]),
                         v3(sh->look[0], sh->look[1], sh->look[2]), sh->fov, W, H);

        float env = env_at(sh, fr.local);
        if (k == k0 && getenv("TOON_PROBE")) {
            float sx0, sy0, sz0, sx1, sy1, sz1;
            V3 v0 = cam_view(&c, v3(sh->ax, 0.0f, sh->az));
            V3 v1 = cam_view(&c, v3(sh->ax, 1.92f, sh->az));
            cam_project(&c, v0, &sx0, &sy0, &sz0);
            cam_project(&c, v1, &sx1, &sy1, &sz1);
            printf("toon: shot %d feet y=%.1f head y=%.1f of %d (frac %.2f) dist %.2f\n",
                   fr.shot, (double)sy0, (double)sy1, H, (double)((sy0 - sy1) / (double)H),
                   (double)vlen(vsub(v3(sh->ax, 1.0f, sh->az), c.eye)));
        }

        /* staging: walk shots interpolate between the two marks, standing shots have them equal */
        V3 pa = v3(sh->ax + (sh->bx - sh->ax) * u, 0.0f, sh->az + (sh->bz - sh->az) * u);
        V3 pb = v3(sh->cx, 0.0f, sh->cz);

        frame_clear(&f, 34, 38, 46);
        glow_clear(&f);

        FilmLightReq lr;
        lr.set = sh->set; lr.night = sh->night;
        lr.strength = sh->light_strength; lr.dist = sh->light_dist;
        lr.key_gain = 1.0f; lr.bounce = 14.0f; lr.bounce_y = -1.0f;
        /* the key sits in front of whoever is talking, at head height and a little above: a key between two
           people at waist height lights the floor and leaves both faces in shadow, which is what the first
           pass of this film actually rendered. */
        V3 talk_at = (sh->talker == 2) ? pb : pa;
        lr.key_pos[0] = talk_at.x * 0.6f;
        lr.key_pos[1] = 2.55f;
        lr.key_pos[2] = talk_at.z + 2.1f;
        if (sh->set == WU_SET_WOODS) lr.key_pos[0] = lr.key_pos[1] = lr.key_pos[2] = 0.0f;
        lr.key[0] = 1.0f; lr.key[1] = 0.96f; lr.key[2] = 0.90f;
        lr.fill[0] = 0.62f; lr.fill[1] = 0.68f; lr.fill[2] = 0.82f;
        lr.rim[0] = 0.78f; lr.rim[1] = 0.80f; lr.rim[2] = 0.92f;
        rig_free(rig);
        rig = film_light_build(&f, &c, &lr);
        rig_apply(rig, &f);
        film_light_after(&f, &c, sh->set, sh->night);

        FilmShot drawn_shot = fs;
        film_set_lamp(sh->lamp);
        film_set_train(sh->train_x10, sh->train_two);
        film_set_car(sh->car_x);
        film_set_stand(sh->stand_on);
#ifdef TOON_HAS_COVER
        film_set_cover(sh->cover_on);
        film_set_signmode(sh->signmode);
#endif
#ifdef TOON_HAS_HYDRANT
        film_set_hydrant(sh->hy_body, sh->hy_cap);
#endif
#ifdef TOON_HAS_CENTRE
        film_set_centre(sh->centre_mode);
#endif
#ifdef TOON_HAS_CROSSWALK
        film_set_crosswalk(sh->cross_on, sh->beacon_on);
#endif
#ifdef TOON_HAS_BUS
        film_set_bus(sh->bus_mode);
#endif
        /* The character is NOT put in the shadow map. He is inside his own map, at 512 or 1024 texels, and the result is a
           blocky self-shadow crawling over his face and shirt — the "all of the shadows look weird" complaint. In this
           style a character reads better flat-lit with a clean contact shadow on the ground than self-shadowed at
           shadow-map resolution. NULL here means: cast no shadow, receive none. */
        film_build_set(&f, &c, &drawn_shot, sets, fr.local, sh->dur, glow_gain, NULL, pa, sh->night);

        float envA = (sh->talker == 1) ? env : 0.0f;
        float envB = (sh->talker == 2) ? env : 0.0f;
        pose_actor(A, sh->pose_a, t, envA);
        pose_actor(B, sh->pose_b, t, envB);
        if (getenv("WU_ACTOR_DEBUG")) {
            const Mesh *mm = cast_mesh(A->c);
            float ylo = 1e9f, yhi = -1e9f, xlo = 1e9f, xhi = -1e9f;
            for (int q = 0; q < mm->n; ++q) for (int k = 0; k < 4; ++k) {
                V3 w = m4_point(m4_trs(pa, sh->ayaw, 1.0f), mm->q[q].v[k]);
                if (w.y < ylo) ylo = w.y; if (w.y > yhi) yhi = w.y;
                if (w.x < xlo) xlo = w.x; if (w.x > xhi) xhi = w.x;
            }
            fprintf(stderr, "actor at (%.2f,%.2f) scale=%.3f  world x %.2f..%.2f y %.2f..%.2f  cam (%.2f,%.2f,%.2f) fov %.1f\n",
                    (double)pa.x, (double)pa.z, (double)cast_scale(A->c), (double)xlo, (double)xhi,
                    (double)ylo, (double)yhi, (double)c.eye.x, (double)c.eye.y, (double)c.eye.z, (double)sh->fov);
        }
        actor_draw(A, &f, &c, pa, sh->ayaw, envA);
        actor_draw(B, &f, &c, pb, sh->byaw, envB);

        shade_pass(&f, &c);

        /* captions are NOT drawn here: they are drawn after the tonemap, or ACES eats the white and the
           type comes out grey. Dust and AA still belong before it. */
        FilmFinishReq fq;
        memset(&fq, 0, sizeof fq);
        fq.fl = NULL; fq.t = t; fq.cam = &c; fq.fps = FPS;
        film_finish_frame(&f, &fq);

        /* post last: exposure is the calibrated film value, then the fades on top of display bytes */
        film_post_frame(&f, lin, W, H, sh->set, sh->night, sh->expo, (unsigned)(fr.shot * 31 + fr.frame));

        /* CONTACT SHADOWS. The room sets have no shadow map, so without this both characters hover a
           centimetre above their own floor. A planar projection is the right tool: hard-edged, one pass,
           and it lands exactly where the key says it should.
           NOT on the street sets. Those hand the cast mesh to film_build_set and get a real shadow map, so the
           planar pass was a second shadow drawn on top of the first — and at the shallow angles these lenses use
           its projection clipped, leaving a spiked black shape lying across the pavement by the character's hand. */
        V3 ld = vnorm(v3(0.0f, -1.0f, -0.45f));
        /* The planar contact shadow is back ON for the street sets. It was disabled when the cast also sat in the
            shadow map — two shadows over each other, the planar one clipping into spikes. The cast is out of the map
            now (its self-shadow was the blocky mess), so this is the only shadow he has and it is the thing that
            stops him floating. */
        int outdoor_set = 0; (void)outdoor_set;
        /* Only an actor the lens can see gets a shadow. A close-up on one of them still had the other's
           silhouette lying across the bottom of the frame, which reads as a hole in the floor. */
        {
            float sx, sy, sz;
            V3 va_ = cam_view(&c, v3(pa.x, 0.9f, pa.z));
            cam_project(&c, va_, &sx, &sy, &sz);
            if (sz > 0.0f && sx > -40.0f && sx < (float)W + 40.0f && sy > -40.0f && sy < (float)H + 40.0f)
                shadow_planar(&f, &c, cast_mesh(A->c), m4_trs(pa, sh->ayaw, 1.0f), ld, 0.036f, 0.52f);
            V3 vb_ = cam_view(&c, v3(pb.x, 0.9f, pb.z));
            cam_project(&c, vb_, &sx, &sy, &sz);
            if (sz > 0.0f && sx > -40.0f && sx < (float)W + 40.0f && sy > -40.0f && sy < (float)H + 40.0f)
                shadow_planar(&f, &c, cast_mesh(B->c), m4_trs(pb, sh->byaw, 1.0f), ld, 0.036f, 0.52f);
        }

        if (sh->fx == 1 && (k % 3) == 0) glitch(&f, (unsigned)(k / 3));

        if (sh->tag_a && sh->tag_a[0]) {
            float sx, sy, sz;
            V3 v = cam_view(&c, v3(pa.x, 2.28f, pa.z));
            cam_project(&c, v, &sx, &sy, &sz);
            if (sz > 0.1f && sy > 0.0f) draw_tag(&f, sh->tag_a, (int)sx, (int)(sy - 22.0f), 0);
        }
        if (sh->tag_b && sh->tag_b[0]) {
            float sx, sy, sz;
            V3 v = cam_view(&c, v3(pb.x, 2.30f, pb.z));
            cam_project(&c, v, &sx, &sy, &sz);
            /* stacked, not side by side: two heads a metre apart project ~150 px apart and a 300 px plate would
               cover its neighbour */
            if (sz > 0.1f && sy > 0.0f) draw_tag(&f, sh->tag_b, (int)sx, (int)(sy - 92.0f), 1);
        }
        skip_contact_shadow: ;

        if (sh->tag_c && sh->tag_c[0]) {
            float sx, sy, sz;
            V3 v = cam_view(&c, v3(sh->tagc[0], sh->tagc[1], sh->tagc[2]));
            cam_project(&c, v, &sx, &sy, &sz);
            if (sz > 0.1f && sy > 0.0f) draw_tag(&f, sh->tag_c, (int)sx, (int)(sy - 22.0f), 2);
        }
        if (sh->panel && sh->panel[0]) {
            /* "A|B|C" — one field in the generated header instead of a struct of strings */
            char tmp[192];
            snprintf(tmp, sizeof tmp, "%s", sh->panel);
            char *p1 = tmp, *p2 = strchr(tmp, '|'), *p3 = NULL;
            if (p2) { *p2++ = 0; p3 = strchr(p2, '|'); if (p3) *p3++ = 0; }
            draw_panel(&f, p1, p2, p3, sh->fx == 2);
        }

        {
            float cap_a = 0.0f;
            const char *cap = film_caption_at(fl, t, &cap_a);
            if (cap) {
                static const uint8_t cap_col[3] = { 255, 255, 255 };
                static const uint8_t cap_out[3] = { 6, 6, 10 };
                text_face_fit(&f, cap, 0.755f, 0.070f, 0.88f, cap_col, cap_out, 3, NULL);
            }
        }

        float fade_in = 0.25f, fade_out = 0.5f;
        float fk = 1.0f;
        if (t < fade_in) fk = t / fade_in;
        if (total - t < fade_out) fk = (total - t) / fade_out;
        fade(&f, fk);

        if (!y4m_frame(&yw, &f)) { printf("toon: frame %d failed\n", k); break; }
        drawn++;
        if ((k % 60) == 0) printf("toon: frame %d/%d\n", k, frames);
    }
    y4m_close(&yw);
    if (!film_cues_to_wav(fl, 48000.0f, wav)) printf("toon: cue track failed\n");
    double dt = now_ms() - t0;
    printf("toon: wrote %s (%d frames) and %s in %.0f ms (%.1f ms/frame)\n",
           out, drawn, wav, dt, drawn ? dt / (double)drawn : 0.0);
    (void)actor_new;
    /* The frame, the linear buffer and the record are heap objects and this is the only exit that owns them.
       alloc_check caught the frame (521 functions checked elsewhere; this tool is new in the box tree and not yet
       published), and the same function was dropping the other two: 47 s of frames is not a leak anybody notices
       until a batch run does. */
    free(lin);
    frame_release(&f);
    film_sets_free(sets);
    film_free(fl);
    return 0;
}
