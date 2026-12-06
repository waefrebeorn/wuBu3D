/* join_probe -- the pan end of the join, using exactly the calls the mixer makes.
 * A click placed three metres to the LEFT must come back stronger in the left ear, three metres RIGHT in the right ear,
 * and both centred dead ahead - with the arrival times offset by the interaural delay the sphere predicts. */
#include <stdio.h>
#include <math.h>
#include "wu_place.h"
#include "www/wb_atmos.h"

static void click_at(const char *what, float x, float z)
{
    enum { N = 2048 };
    static float in[N], l[N], r[N];
    WuPlace p = wu_place_from(x, 0.0f, z);
    wb_atmos *sp = wb_atmos_create(48000);
    wb_atmos_set_binaural(sp, 1);
    wb_atmos_set_room(sp, 0.0f, 20.0f);
    wb_atmos_set_position(sp, p.az_deg, 0.0f, p.dist_m);
    for (int i = 0; i < N; ++i) in[i] = 0.0f;
    in[0] = 1.0f;                                    /* an impulse: arrival order is readable directly */
    wb_atmos_process(sp, in, l, r, N);
    double el = 0.0, er = 0.0; int first_l = -1, first_r = -1;
    for (int i = 0; i < N; ++i) {
        el += (double)l[i] * l[i]; er += (double)r[i] * r[i];
        if (first_l < 0 && fabsf(l[i]) > 1e-4f) first_l = i;
        if (first_r < 0 && fabsf(r[i]) > 1e-4f) first_r = i;
    }
    printf("   %-12s az %+6.1f  d %.1f m  ->  L %.5f  R %.5f   first arrival L %d  R %d   %s\n",
           what, (double)p.az_deg, (double)p.dist_m, sqrt(el), sqrt(er), first_l, first_r,
           (sqrt(el) > sqrt(er) ? "LEFT" : (sqrt(er) > sqrt(el) ? "RIGHT" : "CENTRE")));
    wb_atmos_free(sp);
}

int main(void)
{
    printf("events placed in the world, panned by the binaural stage:\n");
    click_at("ahead 3 m",  0.0f, -3.0f);
    click_at("left 3 m",  -3.0f,  0.0f);
    click_at("right 3 m",  3.0f,  0.0f);
    click_at("behind 3 m", 0.0f,  3.0f);
    click_at("left 6 m",  -4.0f, -4.0f);
    return 0;
}
