#include "film_draw.h"
#include "film_light.h"
#include "film_post.h"

void film_draw_subframe(Frame *f, Cam *cam, const FilmDrawReq *r, float *lin, int w, int h)
{
    film_build_set(f, cam, r->shot, r->sets, r->local, r->dur, r->glow_gain,
                   r->cast ? cast_mesh(r->cast) : NULL, v3(0, 0, 0), r->night);

    /* posed and skinned BEFORE shading, so the character is lit and shadowed like the set it stands in */
    if (r->cast) {
        cast_pose_idle(r->cast, r->t);
        cast_draw(r->cast, f, cam);
    }

    shade_pass(f, cam);

    /* THE BACKDROP, between the shade pass and the post chain. The depth buffer is final here and nothing has been
       graded yet, which is the only window where "no geometry reached this pixel" is still known and the sky can
       receive the same look as everything else. v1 of the sky body shipped this ordering in the demo and the item-16
       gate hashed it; this is the film record's route to the same call.
       sky_apply refuses a frame with no depth buffer and fills nothing where geometry exists, so the pass owns both
       edge cases and this caller does not restate them. */
#ifndef WU_FILM_NO_SKY
    Sky sky;
    if (film_light_sky(r->shot, &sky)) sky_apply(f, cam, &sky, r->sky_st);
#else
    /* The negative control `make film_sky_gate` builds: the record still carries its sky, film_light_sky still says
       yes, and the pass is compiled out. The gate must fail on exactly the printed count and the frame hash — which is
       the only way to know the count it checks is the pass's and not a number the tool prints on its own. */
    (void)r; (void)f; (void)cam;
#endif

    /* The post chain, including the sRGB decode that has to happen BEFORE ACES — and the calibrated exposure — lives in
       film_post. Getting that order wrong turned the first render into a grey wash, and it cost a day to find. */
    film_post_frame(f, lin, w, h, r->shot->set, r->night, r->expo, r->seed);
}
