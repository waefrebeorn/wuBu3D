/* toon_looks -- the two leads' looks and actors, moved out of toon.c main by the size gate. TOON_HAIR /
   TOON_MOOD arrive on the same compile line as toon.c (this TU travels in TOONSRC), so a per-film
   define still lands exactly where it did when the block lived in main. */
#include "toon_looks.h"
#include "cast_looks.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* THE POOL. castlib generates one CastLook per catalog row; this builds an Actor for every one of
   them once, and the stage binds the two named by each shot. A NULL tag falls back to the first
   two (james, wubu), so the old two-lead film still runs unchanged. */
#define POOL_MAX 256
static Actor *pool[POOL_MAX];
static int pool_n;

static unsigned tag_hash(const char *s)
{
    unsigned h = 2166136261u;
    for (; *s; ++s) { h ^= (unsigned char)*s; h *= 16777619u; }
    return h;
}

int toon_pool_init(void)
{
    if (pool_n) return 1;
    for (int i = 0; i < TOON_POOL_N && pool_n < POOL_MAX; ++i) {
        const CastAsset *a = &TOON_ASSETS[i];
        Actor *ac = toon_actor_new(&a->look, a->scale);
        if (!ac) continue;
        ac->blink_phase = (float)(tag_hash(a->tag) % 240) / 100.0f;
        pool[pool_n++] = ac;
    }
    return pool_n > 0;
}

void toon_cast_bind(const char *tag_a, const char *tag_b, Actor **A, Actor **B)
{
    if (!pool_n) toon_pool_init();
    Actor *a = NULL, *b = NULL;
    if (tag_a && tag_a[0])
        for (int i = 0; i < pool_n; ++i) if (strcmp(TOON_ASSETS[i].tag, tag_a) == 0) { a = pool[i]; break; }
    if (tag_b && tag_b[0])
        for (int i = 0; i < pool_n; ++i) if (strcmp(TOON_ASSETS[i].tag, tag_b) == 0) { b = pool[i]; break; }
    if (a) *A = a; else if (pool_n) *A = pool[0];
    if (b) *B = b; else if (pool_n > 1) *B = pool[1]; else if (pool_n) *B = pool[0];
}
#define PETRIFY_LUMA_R 0.299f /* Rec.601 luma weights (petrify preserves luminance) */
#define BRICK_TINT_R 1.18f  /* fired-clay tint multipliers on preserved luminance */
#define BRICK_TINT_G 0.72f
#define BRICK_TINT_B 0.55f
#define PETRIFY_LUMA_G 0.587f
#define PETRIFY_LUMA_B 0.114f
#define PETRIFY_TINT_R 0.94f  /* cool stone cast: red down, blue up */
#define PETRIFY_TINT_G 0.99f
#define PETRIFY_TINT_B 1.06f
#define PETRIFY_CLAMP 255.0f
#define DISGUISE_HAIR_STYLE 3 /* bob */
#define DISGUISE_HAIR_R 240   /* white wig */
#define DISGUISE_HAIR_G 238
#define DISGUISE_HAIR_B 232
#define DISGUISE_SHIRT_R 232  /* pink floral dress */
#define DISGUISE_SHIRT_G 150
#define DISGUISE_SHIRT_B 175
#define DISGUISE_PANTS_R 200  /* skirt */
#define DISGUISE_PANTS_G 110
#define DISGUISE_PANTS_B 140

/* PETRIFY (frosteeze/lucy statue devices): the same look, stone. Every garment
   colour desaturates to its own luminance with a cool cast, cloth pattern goes
   plain. Env-staged (WU_PETRIFY_TEST=1 petrifies A, =2 both) until a shot field
   carries per-shot look swaps. */
static void petrify_look(CastLook *l)
{
    unsigned char *sets[4] = { l->shirt, l->pants, l->hair, l->skin };
    for (int i = 0; i < 4; ++i) {
        float lum = PETRIFY_LUMA_R * sets[i][0] + PETRIFY_LUMA_G * sets[i][1] + PETRIFY_LUMA_B * sets[i][2];
        sets[i][0] = (unsigned char)(lum * PETRIFY_TINT_R);
        sets[i][1] = (unsigned char)(lum * PETRIFY_TINT_G);
        sets[i][2] = (unsigned char)(lum * PETRIFY_TINT_B > PETRIFY_CLAMP ? PETRIFY_CLAMP : lum * PETRIFY_TINT_B);
    }
    l->pattern = 0;
}

/* BRICK (justblox touch-brick intake, GAPS BC): the petrify sibling with a warm
   brick tint -- touch gone wrong in that town turns the victim to brickwork.
   Same luminance-preserving desaturation, tinted (1.18, 0.72, 0.55) toward
   fired clay. Env-staged (WU_BRICK_TEST=1 bricks A, =2 both). */
static void brick_look(CastLook *l)
{
    unsigned char *sets[] = { l->shirt, l->pants, l->hair, l->skin };
    for (int i = 0; i < (int)(sizeof(sets) / sizeof(sets[0])); ++i) {
        float lum = PETRIFY_LUMA_R * sets[i][0] + PETRIFY_LUMA_G * sets[i][1] + PETRIFY_LUMA_B * sets[i][2];
        sets[i][0] = (unsigned char)(lum * BRICK_TINT_R > PETRIFY_CLAMP ? PETRIFY_CLAMP : lum * BRICK_TINT_R);
        sets[i][1] = (unsigned char)(lum * BRICK_TINT_G);
        sets[i][2] = (unsigned char)(lum * BRICK_TINT_B);
    }
    l->pattern = 0;
}

/* DISGUISE (creativestorytv last-male-tung, GAPS BB): the lead in elderly-woman
   disguise -- white bob wig + pink floral dress colours over the SAME body and
   face (the gag is that the disguise is wardrobe only). Env-staged
   (WU_DISGUISE_TEST=1 disguises A). */
static void disguise_look(CastLook *l)
{
    l->hair_style = DISGUISE_HAIR_STYLE;
    l->hair[0] = DISGUISE_HAIR_R; l->hair[1] = DISGUISE_HAIR_G; l->hair[2] = DISGUISE_HAIR_B;
    l->shirt[0] = DISGUISE_SHIRT_R; l->shirt[1] = DISGUISE_SHIRT_G; l->shirt[2] = DISGUISE_SHIRT_B;
    l->pants[0] = DISGUISE_PANTS_R; l->pants[1] = DISGUISE_PANTS_G; l->pants[2] = DISGUISE_PANTS_B;
    l->pattern = 1;      /* printed floral cloth, kept */
}

int toon_build_cast(Actor **A_out, Actor **B_out)
{
    if (toon_pool_init()) {
        *A_out = pool[0];
        *B_out = pool_n > 1 ? pool[1] : pool[0];
        return *A_out != NULL;
    }
    CastLook james, wubu;
    /* EVERY LOOK IS BUILT FROM THE DEFAULT, even one that overrides most of it. `wubu` used to be filled field by
       field and never passed through cast_look_default, so `mood` and `pattern` were whatever was on the stack:
       build_face read a different brow per process and mk_torso read a different shirt pattern, and frame 720 changed
       in a 24-px strip from run to run (item 27). A struct that a reader consumes field by field has to be complete
       before it is handed over. */
    cast_look_default(&james);
    cast_look_default(&wubu);
    james.face = 2;
#ifdef TOON_HAIR
    james.hair_style = TOON_HAIR;         /* 1 curly, 3 bob, 4 spiky, 5 side-part */
#endif
    /* NOT A MISSING DEFAULT. A sensible-looking "else james.hair_style = 1" was tried here on the theory that the lead's
       hair lived only inside this #ifdef and defaulted to none. It built, it rendered, and frame 30 came back BYTE-
       IDENTICAL (253681), which means the field was already set on this build. The bald-looking crown in the close crop is
       therefore not a missing hair_style, and the guess is reverted rather than left in the source looking like a fix. */#ifdef TOON_MOOD
    james.mood = TOON_MOOD;               /* per-film emotional register: 1 sad, 2 angry, 3 worried */
#endif
    james.pattern = 1;                    /* checked cloth: the references all wear printed fabric */                       /* the mouth is the animator's */
    james.shirt[0] = 44; james.shirt[1] = 116; james.shirt[2] = 126;   /* teal: the room's walls are pale violet */
    /* james.hair[] WAS NEVER SET. Only hair_style came through TOON_HAIR, so the lead's hair colour was whatever
       cast_look_default leaves in the struct -- and on screen his head is a white lid with pink at the temples and a red
       band across the brow: three colours that belong to no one. The other character was always given a full block of
       colours here; this one was not. Dark brown, which is what the reference lead wears. */
    james.hair[0] = 40; james.hair[1] = 28; james.hair[2] = 24;

    /* WUBU, the agent: aluminium body, a flat cap of a head-top, no hair mass. Identity beyond colour is
       height (1.06) and the cap, because a recolour is not a character. */
    /* MID ALUMINIUM, NOT 214/218/224. At that value every channel clipped under the key light and B rendered as a white
       slab with no form -- a mannequin standing beside a saturated lead. 150/158/170 keeps the metal read (a slight blue
       bias in the shadow) and never clips; the shirt drops to steel blue so it stops matching the skin. */
    /* A MAN, NOT AN AGENT. This character was cast as "the agent: aluminium body, a flat cap of a head-top, no hair mass"
       -- skin 150/158/170, hair_style 2 (a lid), face 2 (eyes, no mouth). In a two-hander about waiting for a bus that
       reads as a refrigerator with eyes standing next to a person, and it is what the eye kept rejecting: pale metal skin
       under a warm key clips to white, a flat lid is not hair, and a face with no mouth cannot be a man who has nothing
       to say. Same height (1.06) keeps him the taller of the two; the rest is a person. */
    wubu.shirt[0] = 138; wubu.shirt[1] = 66;  wubu.shirt[2] = 52;    /* rust, saturated enough to hold against the key */
    wubu.pants[0] = 54;  wubu.pants[1] = 62;  wubu.pants[2] = 84;
    wubu.hair[0] = 44;   wubu.hair[1] = 32;   wubu.hair[2] = 26;
    wubu.skin[0] = 176;  wubu.skin[1] = 128;  wubu.skin[2] = 96;    /* warm mid-brown, not aluminium */
    wubu.hair_style = 1; wubu.face = 1;

    const char *pet = getenv("WU_PETRIFY_TEST");
    if (pet && pet[0] && pet[0] != '0') petrify_look(&james);
    if (pet && pet[0] == '2') petrify_look(&wubu);
    { const char *brk = getenv("WU_BRICK_TEST");
      if (brk && brk[0] && brk[0] != '0') brick_look(&james);
      if (brk && brk[0] == '2') brick_look(&wubu); }
    { const char *dis = getenv("WU_DISGUISE_TEST");
      if (dis && dis[0] && dis[0] != '0') disguise_look(&james); }
    /* RUST (justblox water-rust intake): the petrify sibling -- touch gone wrong.
       Flat rust-brown palette (mottling is a texture we do not have), plain cloth. */
    if (getenv("WU_RUST_TEST")) {
        james.skin[0] = 150; james.skin[1] = 94; james.skin[2] = 56;
        james.shirt[0] = 122; james.shirt[1] = 72; james.shirt[2] = 42;
        james.pants[0] = 84; james.pants[1] = 54; james.pants[2] = 36;
        james.hair[0] = 96; james.hair[1] = 58; james.hair[2] = 34;
        james.pattern = 0;
    }
    /* DUPLICATE (doppelganger intake): B wears A's exact look at A's scale and blink phase -- the same person twice. */
    int dup = 0;
    { const char *du = getenv("WU_DUP_TEST"); if (du && du[0] && du[0] != '0') { wubu = james; dup = 1; } }
    Actor *A = toon_actor_new(&james, 1.0f);
    Actor *B = toon_actor_new(&wubu, dup ? 1.0f : 1.06f);
    /* PHASE, NOT A SHARED CLOCK. Two characters blinking on the same frame read as one mechanism; 1.7 s apart they read as two
       people. A is the film's lead and blinks on the beat the audience is already watching. */
    if (A) A->blink_phase = 0.0f;
    if (B) B->blink_phase = dup ? 0.0f : 1.70f;
    if (!A || !B) return 0;
    *A_out = A; *B_out = B;
    return 1;
}
