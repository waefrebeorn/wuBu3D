/* wu_nav — A* on a cost grid, inflated by an agent radius, with a string-pulled path.

Ingested from legacy/navmesh.c. For video this is not gameplay: it is how a character walks a route that
respects obstacles without the animator plotting every waypoint, and how a crowd can be scattered and still
move.

The grid is a COST FIELD, not a bitmap: 0 = blocked, 255 = free, in between = expensive (sand, stairs). A*
runs 8-connected with diagonal cost and an octile heuristic, then `nav_smooth` string-pulls the result so the
actor walks straight lines instead of stair-steps.

Inflation is the step people forget: a path that fits a point does not fit a body. `nav_inflate` grows the
obstacles by the agent radius before planning, which is why a 1-cell gap closes for anything wider than a
point.
*/
#ifndef WU_WU_NAV_H
#define WU_WU_NAV_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "wu_math.h"

/* Grow every blocked cell by `radius` cells (8-connected dilation), in place. */
void nav_inflate(uint8_t *grid, int w, int h, int radius);

/* A* over the cost field. Writes cell indices (y*w+x) from start to goal; returns the number written, or 0
   when there is no route. `max` caps the output. */
int nav_path(const uint8_t *grid, int w, int h, int sx, int sy, int tx, int ty, int *out, int max);

/* String-pull a cell path into straight runs: keeps the endpoints, drops a waypoint whose removal keeps the
   line clear. pts are (x,y) pairs in cell space; returns the new count. */
int nav_smooth(const uint8_t *grid, int w, int h, float *pts, int n, float radius);

/* Straight line clear of blocked cells? Used by the smoother and worth testing on its own. */
int nav_clear_line(const uint8_t *grid, int w, int h, float x0, float y0, float x1, float y1, float radius);

#endif /* WU_WU_NAV_H */
