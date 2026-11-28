/* wu_scene implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_scene.h"
#include <stdio.h>
#include <string.h>


/* ---------------------------------------------------------------- scene graph */




Node *node_new(const char *name, V3 pos)
{
    Node *n = (Node *)calloc(1, sizeof(Node));
    if (!n) { fprintf(stderr, "oom\n"); exit(1); }
    snprintf(n->name, sizeof(n->name), "%s", name);
    n->pos = pos;
    n->scale = 1.0f;
    n->visible = 1;
    n->world = m4_identity();
    mesh_init(&n->mesh);
    return n;
}

/* append, not prepend: a scene graph should visit children in the order they were declared, because
   layout, draw order and script expectations all read that order. Prepending silently reversed every
   panel (3 stacked children arranged 1.45 / 0.85 / 0.25) and made the layout test the thing that
   noticed. */
void node_add(Node *parent, Node *child)
{
    child->parent = parent;
    child->sibling = NULL;
    if (!parent->child) { parent->child = parent->last = child; return; }
    if (!parent->last) {                       /* tail unknown (a child was detached): find it once */
        Node *k = parent->child;
        while (k->sibling) k = k->sibling;
        parent->last = k;
    }
    parent->last->sibling = child;
    parent->last = child;
}

/* Unlink a child from its parent, repairing the parent's append tail. Leaving last pointing at a
   detached node is a delayed bug: the next node_add(parent, x) follows the stale tail and links x into
   the subtree the node moved TO, so a root child silently disappears. That is exactly how the host's
   layout script lost p3: prim p1..p3, parent two of them, and the third never reached the root. */
void node_detach(Node *c)
{
    if (!c || !c->parent) return;
    Node *p = c->parent;
    Node **pp = &p->child, *prev = NULL;
    while (*pp && *pp != c) { prev = *pp; pp = &(*pp)->sibling; }
    if (*pp != c) return;
    *pp = c->sibling;
    if (p->last == c) p->last = prev;      /* only the tail needs repairing; a middle hole does not */
    c->parent = NULL;
    c->sibling = NULL;
}

void node_update(Node *n, M4 parent_world)
{
    M4 local = m4_trs(n->pos, n->rot_y, n->scale);
    n->world = m4_mul(parent_world, local);
    for (Node *c = n->child; c; c = c->sibling) node_update(c, n->world);
}

void node_free(Node *n)
{
    /* stash `next` BEFORE freeing: reading c->sibling after node_free(c) is a use-after-free, and it
       segfaults on the first teardown rather than on the first render, which is why it shows up late */
    Node *c = n->child;
    while (c) {
        Node *next = c->sibling;
        node_free(c);
        c = next;
    }
    mesh_free(&n->mesh);
    free(n);
}



void scene_update(Scene *s)
{
    if (s->root) node_update(s->root, m4_identity());
}

Node *node_find(Node *n, const char *name)
{
    if (!n) return NULL;
    if (strcmp(n->name, name) == 0) return n;
    for (Node *c = n->child; c; c = c->sibling) {
        Node *r = node_find(c, name);
        if (r) return r;
    }
    return NULL;
}

