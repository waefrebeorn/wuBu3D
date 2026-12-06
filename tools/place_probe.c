/* place_probe -- the join between film time and world place, checked as a table.
 * Listener at the origin facing -Z. Expected: ahead is azimuth 0 with the delay of its distance; right is +90 and the
 * gains swap; behind is 180 and CENTRED (both ears equidistant); the delay grows 2.9 ms per metre. */
#include <stdio.h>
#include "wu_place.h"

int main(void)
{
    struct { const char *what; float x, y, z; } cases[] = {
        { "ahead 5 m",     0.0f, 0.0f, -5.0f },
        { "right 5 m",     5.0f, 0.0f,  0.0f },
        { "left 5 m",     -5.0f, 0.0f,  0.0f },
        { "behind 5 m",    0.0f, 0.0f,  5.0f },
        { "ahead-right",   3.0f, 0.0f, -3.0f },
        { "above 3 m",     0.0f, 3.0f,  0.0f },
        { "bus at 8 m",   -6.0f, 0.0f, -5.0f },
        { "far 40 m",      0.0f, 0.0f,-40.0f },
    };
    printf("%-14s %8s %8s %9s %7s %7s %7s\n", "position", "az", "dist", "delay", "L", "R", "att");
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        WuPlace p = wu_place_from(cases[i].x, cases[i].y, cases[i].z);
        printf("%-14s %8.1f %8.2f %7.1f ms %7.3f %7.3f %7.3f\n", cases[i].what,
               (double)p.az_deg, (double)p.dist_m, (double)p.delay_ms, (double)p.gl, (double)p.gr, (double)p.att);
    }
    printf("\nnested spaces (a child place composed through one parent):\n");
    WuSpace street = { 0.0f, 0.0f, 0.0f, 0.0f };
    WuSpace bus    = { 0.0f, 0.0f, -5.0f, 90.0f };     /* the bus sits 5 m ahead and faces right */
    WuPlace a  = wu_place_in(&street, 0.0f, 0.0f, -5.0f);
    WuPlace b  = wu_place_in(&bus, 0.0f, 0.0f, -1.0f);  /* one metre ahead INSIDE the bus */
    WuPlace cc = wu_place_in(&bus, -1.0f, 0.0f, 0.0f);  /* one metre to the bus's left */
    printf("   street, 5 m ahead            az %+6.1f  d %.2f\n", (double)a.az_deg, (double)a.dist_m);
    printf("   bus facing +90, 1 m ahead    az %+6.1f  d %.2f  (expect right of centre)\n", (double)b.az_deg, (double)b.dist_m);
    printf("   bus facing +90, 1 m to left  az %+6.1f  d %.2f  (expect near ahead)\n", (double)cc.az_deg, (double)cc.dist_m);
    return 0;
}