/* wu_layout — module of the wu3d engine (ranges [(378, 454)] of the former single TU). */
#ifndef WU_WU_LAYOUT_H
#define WU_WU_LAYOUT_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_scene.h"


typedef struct {
    float w, h, d;          /* desired size from measure */
} Desired;
typedef struct {
    float gap;
    int axis;               /* 0 = x, 1 = y, 2 = z */
    int align;              /* 0 = start, 1 = centre, 2 = end (across the axis) */
    float extent;           /* the space the panel was given; 0 = grow to fit */
} Panel;

int node_child_count(Node *);
Desired measure(Node *, Panel);
void arrange(Node *, Panel , float origin[3]);

#endif /* WU_WU_LAYOUT_H */
