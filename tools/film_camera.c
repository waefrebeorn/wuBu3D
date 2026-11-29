#include "film_camera.h"
#include "../src/wu_cartoon.h"

Cam film_camera_solve(const WuFilm *fl, const FilmShot *sh, int shot, float a,
                      int spline, float boil, unsigned frame, int w, int h)
{
    V3 eye;
    if (spline) {
        FilmShot sp, sn, sn2;
        int n = film_count(fl);
        if (!film_shot(fl, shot > 0 ? shot - 1 : shot, &sp)) sp = *sh;
        if (!film_shot(fl, shot + 1 < n ? shot + 1 : shot, &sn)) sn = *sh;
        if (!film_shot(fl, shot + 2 < n ? shot + 2 : shot, &sn2)) sn2 = sn;
        V3 p0 = v3(sp.cam[0], sp.cam[1], sp.cam[2]);
        V3 p1 = v3(sh->cam[0], sh->cam[1], sh->cam[2]);
        V3 p2 = v3(sn.cam[0], sn.cam[1], sn.cam[2]);
        V3 p3 = v3(sn2.cam[0], sn2.cam[1], sn2.cam[2]);
        eye = catmull_rom3(p0, p1, p2, p3, a);
    } else {
        eye = v3(sh->cam[0] + 0.35f * sinf(a), sh->cam[1], sh->cam[2]);
    }
    if (boil > 0.0f) {
        V3 b = boil_offset(frame, (uint32_t)(shot * 7919 + 13), boil);
        eye = vadd(eye, b);
    }
    return cam_make(eye, v3(sh->look[0], sh->look[1], sh->look[2]), sh->fov_deg, w, h);
}
