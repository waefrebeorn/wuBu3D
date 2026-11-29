/* wu_scene — module of the wu3d engine (ranges [(271, 377)] of the former single TU). */
#ifndef WU_WU_SCENE_H
#define WU_WU_SCENE_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_mesh.h"


typedef struct Node Node;
struct Node {
    char name[32];
    V3 pos;
    float rot_y, scale;
    Mesh mesh;              /* owned */
    int has_mesh;
    int visible;
    int two_sided;          /* cards, leaves, decals, backdrops: drawn from both faces */
    int unlit;              /* face decals, signs: painted, not lit */
    M4 world;
    Node *parent, *child, *sibling;
    Node *last;             /* tail of the child list, so appending is O(1) instead of O(n) */
};
/* wu-opaque-exempt: Scene stays open — Node is already the public tree type, so hiding its two structural fields would
   mean 79 accessor call sites for nothing. Handles that hide real state (WuCut, WuFilm, WuRig, Grade) are opaque; this
   is a two-field value that owns a pointer to an already-public node tree. */
typedef struct {
    Node *root;
    int count;
} Scene;

Node * node_new(const char *, V3);
void node_add(Node *, Node *);
void node_detach(Node *);
void node_update(Node *, M4);
void node_free(Node *);
void scene_update(Scene *);
Node * node_find(Node *, const char *);

#endif /* WU_WU_SCENE_H */
