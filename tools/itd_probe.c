/* itd_probe -- the timing cue, against the published curve.
 * Woodworth (sphere, a = 0.0875 m, c = 343 m/s) peaks at 665 us at 90 degrees, rises as the sine of nothing and falls
 * back to zero behind. Free-field measurements put the human maximum at 680-700 us. */
#include <stdio.h>
#include "www/wb_atmos.h"

int main(void)
{
    wb_atmos *sp = wb_atmos_create(48000);
    wb_atmos_set_binaural(sp, 1);
    float az[] = { 0.0f, 15.0f, 30.0f, 60.0f, 90.0f, 120.0f, 135.0f, 180.0f };
    printf("ITD by azimuth (sphere a=0.0875 m, c=343 m/s):\n");
    for (unsigned i = 0; i < sizeof az / sizeof az[0]; ++i) {
        wb_atmos_set_position(sp, az[i], 0.0f, 3.0f);
        printf("   az %+6.1f -> %6.0f us\n", (double)az[i], (double)wb_atmos_itd_us(sp));
    }
    wb_atmos_free(sp);
    return 0;
}
