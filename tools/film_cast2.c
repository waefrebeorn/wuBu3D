/* film_cast2 — the second person in a two-hander.

   film_cut owned two things it should not have: the look of somebody else's neighbour, and the arithmetic that puts him
   on the shot's B mark. Both are one subject, and film_cut was 20 lines over the 600-line limit that pushed it there.
   What stays in film_cut is the question "is there a second person in this shot at all"; what lives here is the answer.

   Nothing in this file runs unless a document carries a `pose_b`: no existing film does, so every frame of every film
   written before it is unchanged, and the run prints no "second body" line unless one exists.
*/
#include "film_cast2.h"

#include <stdio.h>

/* A SECOND BODY, OR NULL. Two marks a metre apart with the same shirt and the same hair is a mirror, not a conversation,
   so the neighbour has his own look: red shirt, dark trousers, flat cap, eyes only, a worried brow, check cloth. The
   fields were all already in CastLook -- they are what the references' printed fabric and expressive faces needed. */
FilmCast *film_cast2_new(int any_pose_b)
{
    if (!any_pose_b) return NULL;

    CastLook l2;
    cast_look_default(&l2);
    l2.shirt[0] = 0.62f; l2.shirt[1] = 0.16f; l2.shirt[2] = 0.14f;
    l2.pants[0] = 0.16f; l2.pants[1] = 0.18f; l2.pants[2] = 0.26f;
    l2.hair[0]  = 0.10f; l2.hair[1]  = 0.09f; l2.hair[2]  = 0.08f;
    l2.hair_style = 2;      /* the flat cap, so the two heads read apart at a glance */
    l2.face = 2;            /* eyes only: the animator draws the lead's mouth, this face does not speak */
    l2.mood = 3;            /* worried */
    l2.pattern = 4;         /* check with dots */

    FilmCast *c = cast_new_look(v3(0.0f, 0.0f, 0.0f), 1.0f, &l2);
    if (!c) { printf("film_cut: could not rig the second body\n"); return NULL; }
    printf("film_cut: second body rigged from %d joints\n", cast_joints(c));
    return c;
}

/* Fill the draw request for one shot. Returns 1 when a second person is standing in this shot, 0 otherwise -- the caller
   uses that 0/1 to keep the lead's walk semantics exactly as they were: a B mark without a pose is still a walk target. */
int film_cast2_fill(FilmDrawReq *dr, int pose_b, float bx, float bz, float byaw, FilmCast *cast2)
{
    if (!dr || !cast2 || !pose_b) {
        if (dr) { dr->cast2 = NULL; dr->pose2 = 0; dr->cast2_walk = 0;
                  dr->stage2 = v3(0.0f, 0.0f, 0.0f); dr->yaw2 = 0.0f; }
        return 0;
    }
    dr->cast2 = cast2;
    dr->pose2 = pose_b;
    dr->cast2_walk = 0;
    /* Built at the origin like the lead, so the mark IS the displacement. */
    dr->stage2 = v3(bx, 0.0f, bz);
    dr->yaw2 = byaw;
    return 1;
}
