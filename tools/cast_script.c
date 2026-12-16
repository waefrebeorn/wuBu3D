/* cast_script.c -- the anthology edit, in C11. Emits tools/cast_script.h: the shot list, the
   per-shot cast tags, and the caption track. The renderer stays C11; this is the document that
   feeds it, generated from a table so a re-take is a data edit, not a recompile of the staging code.

   Mark convention (toon_lens.h): A walks from (ax,az) to (bx,bz); B stands at (cx,cz). A shot with
   pose_b > 0 keeps the authored camera (the reframe solver deliberately does not frame two people).
   A single-character shot puts B at the 40,40 placeholder so the stage does not draw a ghost. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>

typedef struct {
    int set;
    float dur;
    float cam[3], look[3];
    float ax, az, bx, bz, cx, cz;
    float ayaw, byaw;
    int pose_a, pose_b, talker;
    const char *tag_a, *tag_b;
    const char *cap;
    float light, dist, expo;
} Shot;

static Shot two(int set, float dur, const char *ta, const char *tb, int pa, int pb, int talk, const char *cap)
{
    Shot s;
    memset(&s, 0, sizeof s);
    s.set = set; s.dur = dur;
    s.cam[0] = 0.08f; s.cam[1] = 1.55f; s.cam[2] = 5.20f;
    s.look[0] = 0.05f; s.look[1] = 1.20f; s.look[2] = -2.20f;
    s.ax = -0.62f; s.az = -1.75f; s.bx = -0.62f; s.bz = -1.75f;
    s.cx = 0.78f;  s.cz = -1.90f;
    s.ayaw = 0.42f; s.byaw = -0.42f;
    s.pose_a = pa; s.pose_b = pb; s.talker = talk;
    s.tag_a = ta; s.tag_b = tb;
    s.cap = cap;
    s.light = 0.50f; s.dist = 12.0f; s.expo = 0.85f;
    if (s.set == 3) { /* WOODS: shoot from the side so the central trunk is not between lens and cast */
        s.cam[0] = 3.5f; s.cam[1] = 1.60f; s.cam[2] = 4.0f;
        s.look[0] = 0.0f; s.look[1] = 1.20f; s.look[2] = -2.20f;
        s.ax = -1.20f; s.az = -1.50f; s.bx = -1.20f; s.bz = -1.50f;
        s.cx = 1.20f; s.cz = -1.70f;
    }
    if (s.set == 12) { /* SWAMP: same side-on framing, tree line behind the cast */
        s.cam[0] = 4.0f; s.cam[1] = 1.60f; s.cam[2] = 3.5f;
        s.look[0] = 0.0f; s.look[1] = 1.20f; s.look[2] = -2.20f;
        s.ax = -1.20f; s.az = -1.70f; s.bx = -1.20f; s.bz = -1.70f;
        s.cx = 1.20f; s.cz = -1.90f;
    }
    return s;
}

static Shot one(int set, float dur, const char *tag, int pose, int talk, const char *cap)
{
    Shot s;
    memset(&s, 0, sizeof s);
    s.set = set; s.dur = dur;
    s.cam[0] = 0.0f; s.cam[1] = 1.55f; s.cam[2] = 3.80f;
    s.look[0] = 0.0f; s.look[1] = 1.25f; s.look[2] = -2.00f;
    s.ax = 0.0f; s.az = -1.80f; s.bx = 0.0f; s.bz = -1.80f;
    s.cx = 40.0f; s.cz = 40.0f;          /* placeholder: B is not drawn */
    s.ayaw = 0.0f; s.byaw = 0.0f;
    s.pose_a = pose; s.pose_b = 0; s.talker = talk;
    s.tag_a = tag; s.tag_b = NULL;
    s.cap = cap;
    s.light = 0.55f; s.dist = 11.0f; s.expo = 0.86f;
    return s;
}

static Shot close_two(int set, float dur, const char *ta, const char *tb, int pa, int pb, int talk, const char *cap)
{
    Shot s = two(set, dur, ta, tb, pa, pb, talk, cap);
    s.cam[2] = 3.90f;
    s.ax = -0.48f; s.az = -1.80f; s.bx = -0.48f; s.bz = -1.80f;
    s.cx = 0.52f;  s.cz = -1.92f;
    s.ayaw = 0.30f; s.byaw = -0.30f;
    return s;
}

int main(void)
{
    Shot shots[25];
    int n = 0;
    /* set ids: 1 SIGN, 3 WOODS, 4 WORKSHOP, 5 CITY, 6 RAIL, 7 CLASSROOM,
       8 MUSHROOM, 9 DESERT, 10 ICE, 11 CASTLE, 12 SWAMP, 13 FACTORY */
    shots[n++] = two(1, 4.0f, "mario", "link", 1, 6, 0,
        "THE ROOM: 143 CHARACTERS, 6 LEVELS");
    shots[n++] = two(5, 3.2f, "sonic", "tails", 4, 6, 0,
        "SONIC AND TAILS TAKE THE ROAD SIGN");
    shots[n++] = two(8, 3.2f, "kirby", "yoshi", 1, 6, 1,
        "KIRBY AND YOSHI IN THE MUSHROOM MEADOW");
    shots[n++] = two(9, 3.4f, "kratos", "donkey_kong", 6, 1, 0,
        "KRATOS MEETS DONKEY KONG IN THE DESERT");
    shots[n++] = two(10, 3.2f, "pikachu", "eevee", 1, 6, 1,
        "PIKACHU AND EEVE IN THE ICE CAVERN");
    shots[n++] = two(11, 3.4f, "bowser", "mario", 6, 1, 0,
        "BOWSER AND MARIO IN THE CASTLE COURTYARD");
    shots[n++] = two(12, 3.2f, "jimothy", "kalani_bear", 1, 6, 1,
        "JIMOTHY AND KALANI BEAR IN THE SWAMP");
    shots[n++] = two(13, 3.4f, "wawario", "baby_shrek", 4, 6, 0,
        "WAWARIO AND BABY SHREK IN THE FACTORY");
    shots[n++] = two(5, 3.4f, "master_chief", "lara", 1, 6, 1,
        "MASTER CHIEF AND LARA ON MAIN STREET");
    shots[n++] = two(6, 3.2f, "solid_snake", "liquid_snake", 6, 1, 0,
        "SOLID SNAKE AND LIQUID ON THE RAIL");
    shots[n++] = two(7, 3.2f, "phoenix", "maya", 1, 6, 1,
        "PHOENIX AND MAYA IN THE CLASSROOM");
    shots[n++] = two(1, 3.6f, "baby_shrek", "shrek_dance", 1, 6, 1,
        "BABY SHREK AND THE SHREK DANCE OGRE");
    shots[n++] = two(3, 3.2f, "skeleton_shield", "punch_monkey", 6, 1, 0,
        "SKELETON SHIELD MEETS PUNCH THE MONKEY");
    shots[n++] = two(8, 3.2f, "ai_baby", "pord", 1, 6, 1,
        "AI BABY AND PORD IN THE MUSHROOM MEADOW");
    shots[n++] = two(9, 3.4f, "jimothy", "two_apples", 4, 6, 0,
        "JIMOTHY AND TWO APPLES IN THE DESERT");
    shots[n++] = two(11, 3.2f, "ps2_filter_kid", "wawario", 1, 6, 1,
        "PS2 FILTER KID AND WAWARIO IN THE CASTLE");
    shots[n++] = two(13, 3.6f, "ishowspeed_shrek", "shrekt", 4, 6, 0,
        "ISHOWSPEED SHREK AND SHREK REKT IN THE FACTORY");
    shots[n++] = two(12, 3.2f, "rumpelstiltskin", "gerald_dolphin", 1, 6, 1,
        "RUMPELSTILTSKIN AND GERALD IN THE SWAMP");
    shots[n++] = two(5, 3.4f, "cloud", "tifa", 1, 6, 1,
        "CLOUD AND TIFA IN THE CITY");
    shots[n++] = two(7, 3.2f, "celes", "terra", 6, 1, 0,
        "CELES AND TERRA IN THE CLASSROOM");
    shots[n++] = two(1, 4.0f, "mario", "luigi", 1, 6, 0,
        "MARIO AND LUIGI IN THE FINAL ROOM");
    shots[n++] = one(1, 3.5f, "kirby", 1, 0,
        "AND KIRBY: THE CAST IS 143 STRONG");
    {   /* the woods level gets a solo: a close side lens that does not put a trunk between it and Tails */
        Shot w = one(3, 3.2f, "tails", 6, 1, "TAILS TAKES THE WOODS");
        w.cam[0] = 2.2f; w.cam[1] = 1.50f; w.cam[2] = 1.50f;
        w.look[0] = 0.78f; w.look[1] = 1.20f; w.look[2] = -1.90f;
        shots[n++] = w;
    }
    shots[n++] = two(1, 4.0f, "baby_shrek", "shrek_dance", 1, 6, 1,
        "BABY SHREK: THE END (FOR NOW)");

    float total = 0.0f;
    for (int i = 0; i < n; ++i) total += shots[i].dur;

    printf("/* GENERATED by tools/cast_script.c -- do not edit; edit the table and re-run. */\n");
    printf("#ifndef CAST_SCRIPT_H\n#define CAST_SCRIPT_H\n");
    printf("#define TOON_SHOT_N %d\n", n);
    printf("#define TOON_W 540\n#define TOON_H 960\n#define TOON_ENV_RATE 60\n");
    printf("#include \"toon_shot.h\"\n\n");
    printf("#define TOON_HAS_SKYREC 1\n");
    printf("#define TOON_SKY_ON 1\n");
    printf("static const FilmSky TOON_SKY = {\n");
    printf("    .on = 1, .strength = 1.0f,\n");
    printf("    .zenith = { 90.0f, 150.0f, 220.0f }, .horizon = { 205.0f, 226.0f, 242.0f }, .ground = { 190.0f, 205.0f, 210.0f },\n");
    printf("    .gamma = 1.1f,\n");
    printf("    .sun = { 0.35f, 0.45f, -0.82f }, .sun_radius = 0.018f, .sun_soft = 0.012f,\n");
    printf("    .sun_col = { 255.0f, 248.0f, 224.0f }, .glow = 1.2f, .glow_pow = 4.0f,\n");
    printf("    .amb_from_sky = 1\n");
    printf("};\n\n");
    printf("static const ToonShot TOON_SHOT[%d] = {\n", n);
    for (int i = 0; i < n; ++i) {
        const Shot *s = &shots[i];
        printf("    { .set = %d, .dur = %.3ff, .cam = { %.3ff, %.3ff, %.3ff }, .look = { %.3ff, %.3ff, %.3ff }, .fov = 58.0f,\n",
               s->set, s->dur, s->cam[0], s->cam[1], s->cam[2], s->look[0], s->look[1], s->look[2]);
        printf("      .ax = %.3ff, .az = %.3ff, .bx = %.3ff, .bz = %.3ff, .cx = %.3ff, .cz = %.3ff,\n",
               s->ax, s->az, s->bx, s->bz, s->cx, s->cz);
        printf("      .ayaw = %.3ff, .byaw = %.3ff, .pose_a = %d, .pose_b = %d, .talker = %d, .line = -1,\n",
               s->ayaw, s->byaw, s->pose_a, s->pose_b, s->talker);
        printf("      .light_strength = %.3ff, .light_dist = %.3ff, .expo = %.3ff,\n", s->light, s->dist, s->expo);
        printf("      .tag_a = \"%s\", .tag_b = ", s->tag_a ? s->tag_a : "");
        if (s->tag_b) printf("\"%s\"", s->tag_b); else printf("NULL");
        printf(" },\n");
    }
    printf("};\n\n");
    printf("static const ToonEnvSpan TOON_ENV_SPAN[1] = { { 0, 10 } };\n");
    printf("static const float TOON_ENV[10] = { 0,0,0,0,0,0,0,0,0,0 };\n\n");
    printf("#define TOON_CAPTION_N %d\n", n);
    printf("static const ToonCaption TOON_CAPTION[%d] = {\n", n);
    float t = 0.0f;
    for (int i = 0; i < n; ++i) {
        float t1 = (i + 1 < n) ? t + shots[i].dur - 0.25f : total - 0.25f;
        const char *cap = shots[i].cap ? shots[i].cap : "";
        /* the renderer adds its own 0.20 s onset; the table gives the shot, not the glyph */
        printf("    { \"%s\", %.3ff, %.3ff },\n", cap, t, t1 > t + 0.2f ? t1 : t + 0.2f);
        t += shots[i].dur;
    }
    printf("};\n\n#endif /* CAST_SCRIPT_H */\n");
    return 0;
}