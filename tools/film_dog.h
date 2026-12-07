/* film_dog — the quadruped the cast never had.

   GAPS section G: @philosophymeme0's "every dog gets one sentence" film is carried entirely by Max, and the
   cast builds humanoids only, so the dog the reference is about could not exist in a frame. This is the
   blocky dog in the cast's own construction language (bevelled boxes, flat colour steps, pivoted groups as
   in toon_actor's arms): compact torso, cube head with a snout and floppy ears hanging beside it, four peg
   legs on shoulder/hip pivots, a short tail on a rear pivot. The poses are the film's beats as parameters,
   not baked states: stand, walk (diagonal trot), carried (legs dangle), lying still (legs folded, head down
   on the paws), one tail wag (caller passes the envelope), the lick (head pitched down to the owner).

   dog_paw_y() runs the same FK the draw uses, so dog_gate checks the drawing's own numbers: paws on the
   ground at stance, clear of it in swing, folded when lying, dangling when carried. */
#ifndef FILM_DOG_H
#define FILM_DOG_H

#include "../src/wu_frame.h"   /* Frame, Cam */
#include "../src/wu_math.h"
#include "../src/wu_mesh.h"    /* Mesh */

typedef struct {
    Mesh body;    /* torso, chest patch, neck stub (dog-local, origin at ground centre) */
    Mesh head;    /* skull, snout, nose, eyes, ears, tongue — authored about the neck pivot */
    Mesh leg;     /* one peg leg + paw, authored about its shoulder/hip pivot; drawn four times */
    Mesh tail;    /* short tail, authored about its rear pivot; drawn rotated up */
} Dog;

typedef struct {
    float speed;      /* 0 = standing; gait swing grows with it */
    float phase;      /* gait clock (radians); caller owns time */
    float carry;      /* 0..1 carried: legs dangle, nose lifts */
    float lying;      /* 0..1 lying still: legs fold, body settles, head drops to the paws */
    float wag;        /* tail-wag envelope 0..1 (the caller rings it once and lets it die) */
    float head_pitch; /* + pitches the nose down (the lick, the dying head-drop) */
    float head_yaw;   /* turns the head aside */
    float breathe;    /* 0..1 chest breath; 0 is the stillness after */
} DogPose;

/* Coat colour is the caller's (the reference dog is pale with darker ears); steps are derived as the cast does. */
Dog *dog_new(const uint8_t coat[3]);
void dog_free(Dog *d);

/* Draw at world pos (ground point under the body centre), facing yaw_degrees (0 = +Z, as the cast). */
void dog_draw(Frame *fr, Cam *cam, const Dog *d, V3 pos, float yaw_degrees, const DogPose *pose);

/* World Y of a leg's paw underside under a pose (leg 0..3: LF, RF, LH, RH) — the gate's FK check.
   The draw and this function share one FK, so the gate cannot pass on a different pose than the frame. */
float dog_paw_y(const DogPose *pose, int leg);

/* Named dimensions (metres at scale 1; the actor beside the dog is ~1.8 m). Shoulder height 0.45 puts the
   dog at a girl's hip — carryable, which is the reference's staging from its first frames. */
#define DOG_SHOULDER_H 0.45f
#define DOG_BODY_HALF_W 0.115f
#define DOG_BODY_HALF_H 0.125f
#define DOG_BODY_HALF_L 0.24f
#define DOG_LEG_LEN 0.38f      /* pivot to paw underside */
#define DOG_NECK_Y 0.46f
#define DOG_NECK_Z 0.24f

#endif /* FILM_DOG_H */
