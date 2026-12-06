/* gait_probe -- what the walk actually says about footfalls.
 * Research: a footfall is triggered by DISTANCE TRAVELLED, not playback time - one contact per stride length of
 * ground covered (stride about 0.75-1.0 m for an adult, longer in the measured sets at 1.4-1.5 m step distance), and
 * walking speed around 1 m/s. So the two numbers that matter are the speed the clip implies and the interval between
 * contacts, and they must be consistent: speed * interval = the ground covered per step. */
#include <stdio.h>
#include "film_gait.h"

int main(void)
{
    float v = gait_speed();
    float dt = gait_step_time();
    printf("gait_speed        %.3f m/s\n", (double)v);
    printf("gait_step_time    %.3f s\n", (double)dt);
    printf("implied cadence   %.2f steps/s (%.0f steps/min)\n", dt > 0.0f ? 1.0f / dt : 0.0f,
           dt > 0.0f ? 60.0f / dt : 0.0f);
    printf("ground per step   %.3f m\n", (double)(v * dt));
    printf("verdict           %s\n",
           (v > 0.4f && v < 2.0f && dt > 0.30f && dt < 1.0f) ? "in the walking range"
                                                            : "OUTSIDE the walking range - the clip, not the sound, is wrong");
    return 0;
}
