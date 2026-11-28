/* wu_scatter — procedural placement: Poisson-disk points, clearings, and per-instance variation.

Ingested from legacy/scatter.c. Uniform random placement clumps: three trees in a heap, a long empty gap,
and the field reads as noise rather than as a place. Bridson's Poisson-disk sampling keeps a minimum
distance between points at O(n) cost by checking a 5x5 neighbourhood in a grid whose cell is r/sqrt(2).

Two controls on top, because every scatter tool ships them: exclusion circles (a clearing, a path, a
doorway — a scatter that fills everything is a texture, not a place) and per-instance rotation/scale drawn
from the same seed, so a field reads as variation instead of as a stamp.
*/
#ifndef WU_WU_SCATTER_H
#define WU_WU_SCATTER_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>

#include "wu_math.h"

typedef struct {
    V2f pos;
    float rot;          /* radians, seeded */
    float scale;        /* seeded, around the requested min/max */
} Instance;

typedef struct {
    float min_dist;     /* Poisson radius */
    V2f origin;         /* area corner */
    V2f extent;         /* area size (positive) */
    int max_points;
    V2f keep_out;       /* centre of a clearing */
    float keep_out_r;   /* 0 disables the clearing */
    float scale_min, scale_max;
    uint32_t seed;
} Scatter;

/* Returns the number of instances written, or -1 on bad arguments/out of memory. */
int scatter_poisson(const Scatter *s, Instance *out, int out_cap);

/* Measured quality of a set: closest pair, and the coefficient of variation of nearest-neighbour distance
   (0 = grid-perfect, ~0.5 = clumped). A sampler is only as good as this number. */
void scatter_stats(const Instance *in, int n, float *min_dist, float *nn_cv);

#endif /* WU_WU_SCATTER_H */
