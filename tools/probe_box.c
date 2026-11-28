/* probe_box — is mk_box's normal array aligned with its face array?

`ink_hull` culls by `dot(normal, eye - centroid)`, so a face whose stored normal does not match its own plane gets
the wrong decision and is extruded in the wrong direction. The first hull test painted a 27 px ring where a 3 px one
was asked for, which is what that failure looks like. This prints each quad's normal against the outward direction
from the box centre, which is the definition of "outward normal" and needs no renderer to check.

    gcc -O2 -std=c11 -Wall -Wextra -Isrc -o /tmp/probe_box tools/probe_box.c src/wu_mesh.c -lm
*/
#include <stdio.h>
#include "wu_mesh.h"

int main(void)
{
    Mesh m;
    mesh_init(&m);
    mk_box(&m, v3(0, 0, 0), v3(1, 1, 1), 200, 200, 200);
    printf("quads %d\n", m.n);
    int bad = 0;
    for (int i = 0; i < m.n; ++i) {
        V3 c = vmul(vadd(vadd(m.q[i].v[0], m.q[i].v[1]), vadd(m.q[i].v[2], m.q[i].v[3])), 0.25f);
        float d = vdot(m.q[i].n, c);
        printf("quad %d: normal (%+.0f %+.0f %+.0f)  centroid (%+.0f %+.0f %+.0f)  dot %+.2f %s\n",
               i, m.q[i].n.x, m.q[i].n.y, m.q[i].n.z, c.x, c.y, c.z, d, d > 0.5f ? "ok" : "<-- WRONG");
        if (!(d > 0.5f)) bad++;
    }
    printf("%d of %d normals point outward\n", m.n - bad, m.n);
    mesh_free(&m);
    return bad ? 1 : 0;
}
