/* wu_layout implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_layout.h"
#include <stdio.h>
#include <string.h>


/* ---------------------------------------------------------------- layout (.WET model) */

/* .WET is two-pass: a panel asks each child how big it wants to be, then arranges them inside the
   space it was given. That is the WPF/FrameworkElement model, and it is the difference between a scene
   that survives a resize and a pile of hand-placed coordinates. This is the 3D equivalent: measure
   gives every child a height, arrange stacks them along an axis with a gap and an alignment. */





int node_child_count(Node *n)
{
    int c = 0;
    for (Node *k = n->child; k; k = k->sibling) c++;
    return c;
}

/* measure: a leaf reports its own bounds; a panel reports the sum of its children plus gaps */
Desired measure(Node *n, Panel p)
{
    Desired d = {0.0f, 0.0f, 0.0f};
    if (!n->child) {
        float s = n->scale;
        d.w = d.h = d.d = s;
        return d;
    }
    int k = node_child_count(n);
    float total = 0.0f, biggest = 0.0f;
    for (Node *c = n->child; c; c = c->sibling) {
        Desired cd = measure(c, p);
        float sz = p.axis == 0 ? cd.w : (p.axis == 1 ? cd.h : cd.d);
        total += sz;
        float across = p.axis == 0 ? cd.h : cd.w;
        if (across > biggest) biggest = across;
    }
    total += p.gap * (float)(k - 1 > 0 ? k - 1 : 0);
    switch (p.axis) {
        case 0: d.w = total; d.h = biggest; d.d = biggest; break;
        case 1: d.h = total; d.w = biggest; d.d = biggest; break;
        default: d.d = total; d.w = biggest; d.h = biggest; break;
    }
    return d;
}

/* arrange: place every child inside the panel's own coordinates. Sizes come from measure, so this is
   deterministic: the same tree always produces the same offsets. */
void arrange(Node *n, Panel p, float origin[3])
{
    int k = node_child_count(n);
    if (!k) return;
    Desired d = measure(n, p);
    float span = p.axis == 0 ? d.w : (p.axis == 1 ? d.h : d.d);
    float start = origin[p.axis];
    if (p.extent > 0.0f) {
        if (p.align == 1) start += (p.extent - span) * 0.5f;
        else if (p.align == 2) start += p.extent - span;
    }
    float cursor = start;
    for (Node *c = n->child; c; c = c->sibling) {
        Desired cd = measure(c, p);
        float sz = p.axis == 0 ? cd.w : (p.axis == 1 ? cd.h : cd.d);
        float pos[3] = {origin[0], origin[1], origin[2]};
        pos[p.axis] = cursor + sz * 0.5f;      /* node origin is its centre */
        c->pos = v3(pos[0], pos[1], pos[2]);
        arrange(c, p, pos);
        cursor += sz + p.gap;
    }
}

