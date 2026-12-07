/* film_street_sky.c -- the clouds over the street.

   THE SKY WAS EMPTY, which is why this file exists: the street set is half sky in a 9:16 frame and a flat gradient there is a
   hole in the picture. Split out of film_street_city.c when that file passed the 600-line size gate -- a move, not a rewrite.
*/
#include "film_sets_priv.h"

#include "../src/wu_math.h"
#include "../src/wu_tex.h"

#define SSKY_PUFFS 7 /* boxes per cloud cluster: table and loop must agree */

/* CLOUDS. Every exterior in this film had an empty sky -- a flat gradient with nothing in it -- and none of the three
   reference shorts ever shows an empty sky; the sky is half the frame in a 9:16 shot. A cloud is five or six flattened
   rounded boxes in two whites, not a sprite: it takes the light, it sits behind the buildings so their rooflines cut its
   base, and it costs six quads. Placed off the camera's own forward axis rather than in world space, because the street
   is shot from six directions and a world-fixed cloud is only in frame from one of them. */
static void cloud_puff(Frame *f, Cam *cam, const Tex *t, float side, float out, float up_y, float scale, const float tint[3])
{
    /* TIGHT, OVERLAPPING, UNEVEN. The first shape spread six puffs 0.85 scale apart, so they read as a row of bricks with
       gaps and each box showed its own dark underside. A cloud is one mass: offsets inside 0.5 scale and sizes from 0.55 to
       0.95 of the cluster, so the boxes interpenetrate and only the outline is made of steps. */
    static const float off[SSKY_PUFFS][4] = {
        {  0.00f,  0.00f, 0.95f }, { -0.42f, -0.06f, 0.80f }, {  0.44f, -0.04f, 0.74f },
        {  0.16f,  0.14f, 0.66f }, { -0.18f,  0.12f, 0.62f }, {  0.02f, -0.14f, 0.72f },
        { -0.62f,  0.02f, 0.55f },
    };
    const float cx = cam->eye.x + cam->fwd.x * out + cam->right.x * side;
    const float cz = cam->eye.z + cam->fwd.z * out + cam->right.z * side;
    for (int i = 0; i < SSKY_PUFFS; ++i) {
        float k = scale * off[i][2];
        film_street_box_quads(f, cam, t,
            v3(cx + off[i][0] * scale, up_y + off[i][1] * scale, cz),
            v3(0.62f * k, 0.30f * k, 0.46f * k), tint, 1);
    }
}

/* THE CLOUDS WERE THE DAYLIGHT. Turning the shot's hour to night only changed the lights and the palette; this file still
   painted white cumulus into every street frame, so a story about the lights going out played under a bright sky with a
   dark tint on the buildings -- "night mode in a video game". The clouds now belong to the hour like everything else. */
static int g_night = 0;
void film_set_night(int on) { g_night = on ? 1 : 0; }
int film_night(void) { return g_night; }   /* the hour, readable by set code that must paint differently at dusk */

void film_street_sky(Frame *f, Cam *cam, const Tex *t)
{
    if (g_night) return;   /* no cumulus at night; the sky is the night gradient from toon_sky.c */
    /* sky: two sheets of depth, so the rooflines are cut by cloud and the cloud behind it is a shade cooler */
    {
        /* FACE NORTH-WEST AND BRIGHT. As 0.97 white against a blue sky the clouds rendered lilac -- the ambient is sky-blue and
           a white surface takes it whole, so they read as dirty. 1.15 in the tint multiplies the tile up instead: the lit faces
           clip to white and the shadowed arms stay pale grey-blue, which is what a cloud does. */
        const float cloud_near[3] = { 1.15f, 1.13f, 1.08f };
        const float cloud_far[3]  = { 0.98f, 0.97f, 1.00f };
        /* HEIGHTS AND SIDES ARE IN THE LENS, NOT IN THE SKY. The first placement put them at 17-23 m up and ±19 m out, which
           at 25 m distance is above the top edge of a portrait frame -- four clouds drew and none was in shot. At 22-30 m
           the top edge is about 14 m, so these sit at 9-13 m and within ±15 m. */
        cloud_puff(f, cam, t,  -7.0f, 24.0f, 10.5f, 3.0f, cloud_near);
        cloud_puff(f, cam, t,   5.0f, 28.0f, 13.0f, 4.0f, cloud_near);
        cloud_puff(f, cam, t,  14.0f, 22.0f,  9.0f, 2.4f, cloud_far);
        cloud_puff(f, cam, t, -15.0f, 30.0f, 12.5f, 3.4f, cloud_far);
    }
}
