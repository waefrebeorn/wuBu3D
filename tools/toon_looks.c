/* toon_looks -- the two leads' looks and actors, moved out of toon.c main by the size gate. TOON_HAIR /
   TOON_MOOD arrive on the same compile line as toon.c (this TU travels in TOONSRC), so a per-film
   define still lands exactly where it did when the block lived in main. */
#include "toon_looks.h"
#include <stdio.h>

int toon_build_cast(Actor **A_out, Actor **B_out)
{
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

    Actor *A = toon_actor_new(&james, 1.0f);
    Actor *B = toon_actor_new(&wubu, 1.06f);
    /* PHASE, NOT A SHARED CLOCK. Two characters blinking on the same frame read as one mechanism; 1.7 s apart they read as two
       people. A is the film's lead and blinks on the beat the audience is already watching. */
    if (A) A->blink_phase = 0.0f;
    if (B) B->blink_phase = 1.70f;
    if (!A || !B) return 0;
    *A_out = A; *B_out = B;
    return 1;
}
