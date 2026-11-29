#include "film_draw.h"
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

    /* The post chain, including the sRGB decode that has to happen BEFORE ACES — and the calibrated exposure — lives in
       film_post. Getting that order wrong turned the first render into a grey wash, and it cost a day to find. */
    film_post_frame(f, lin, w, h, r->shot->set, r->night, r->expo, r->seed);
}
