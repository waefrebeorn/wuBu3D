/* event_probe -- the record can carry a time now. Printed, not pictured. */
#include <stdio.h>
#include "wu_film.h"
#define EP_NEVENTS 8 /* out-of-order probe events: decl and loop must agree */
int main(void)
{
    WuFilm *f = film_new(4, 30.0f);
    if (!f) { printf("event_probe: no film\n"); return 1; }
    /* deliberately out of order, the way a walk emits them: contacts come at irregular times */
    float times[EP_NEVENTS] = { 2.00f, 0.20f, 0.65f, 1.10f, 1.55f, 2.45f, 2.90f, 3.35f };
    for (int i = 0; i < EP_NEVENTS; ++i)
        printf("  add t=%.2f -> index %d\n", (double)times[i],
               film_event_add(f, times[i], WU_EV_STEP_PAVEMENT, 0.8f));
    printf("count %d; read back in time order:\n", film_event_count(f));
    for (int i = 0; i < film_event_count(f); ++i) {
        float t = 0.0f, g = 0.0f; int k = -1;
        film_event_get(f, i, &t, &k, &g);
        printf("  [%d] t=%.2f kind=%d gain=%.2f\n", i, (double)t, k, (double)g);
    }
    printf("rejects negative time: %d (expect -1)\n", film_event_add(f, -1.0f, WU_EV_CLOTH, 1.0f));
    film_free(f);
    return 0;
}
