/* wu_nav implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_nav.h"

/* Movement cost constants (values unchanged): the octile heuristic and the
   diagonal step cost must agree or the heuristic turns inadmissible. */
#define NAV_SQRT2      1.41421356f
#define NAV_TRAVEL_MAX 255.0f /* grid values are bytes: 0 free .. 255 blocked */

void nav_inflate(uint8_t *grid, int w, int h, int radius)
{
    if (!grid || w < 1 || h < 1 || radius < 1) return;
    uint8_t *copy = (uint8_t *)malloc((size_t)w * h);
    if (!copy) return;
    memcpy(copy, grid, (size_t)w * h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (copy[y * w + x] != 0) continue;                 /* only obstacles grow */
            for (int dy = -radius; dy <= radius; ++dy)
                for (int dx = -radius; dx <= radius; ++dx) {
                    if (dx * dx + dy * dy > radius * radius) continue;
                    int nx = x + dx, ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                    grid[ny * w + nx] = 0;
                }
        }
    free(copy);
}

/* octile distance: the heuristic must never overestimate, and on an 8-connected grid with diagonal cost
   sqrt(2) that means octile, not Manhattan */
static float heur(int ax, int ay, int bx, int by)
{
    int dx = abs(ax - bx), dy = abs(ay - by);
    int mn = dx < dy ? dx : dy, mx = dx < dy ? dy : dx;
    return (float)(mx - mn) + NAV_SQRT2 * (float)mn;
}

int nav_path(const uint8_t *grid, int w, int h, int sx, int sy, int tx, int ty, int *out, int max)
{
    if (!grid || !out || w < 1 || h < 1 || max < 1) return 0;
    if (sx < 0 || sy < 0 || tx < 0 || ty < 0 || sx >= w || sy >= h || tx >= w || ty >= h) return 0;
    if (grid[sy * w + sx] == 0 || grid[ty * w + tx] == 0) return 0;

    int n = w * h;
    float *g = (float *)malloc((size_t)n * sizeof(float));
    int *parent = (int *)malloc((size_t)n * sizeof(int));
    uint8_t *closed = (uint8_t *)calloc((size_t)n, 1);
    if (!g || !parent || !closed) { free(g); free(parent); free(closed); return 0; }
    for (int i = 0; i < n; ++i) { g[i] = 1e30f; parent[i] = -1; }

    /* a binary heap over (f, index) — a linear scan is fine for small grids but this is the hot loop of a
       crowd sim, so it is a heap and it stays one */
    typedef struct { float f; int i; } HN;
    HN *heap = (HN *)malloc((size_t)n * 4 * sizeof(HN));
    if (!heap) { free(g); free(parent); free(closed); return 0; }
    int hn = 0;

    int start = sy * w + sx, goal = ty * w + tx;
    g[start] = 0.0f;
    heap[hn].f = heur(sx, sy, tx, ty); heap[hn].i = start; hn++;

    while (hn > 0) {
        /* pop min */
        HN top = heap[0];
        heap[0] = heap[--hn];
        int k = 0;
        for (;;) {
            int l = 2 * k + 1, r = 2 * k + 2, m = k;
            if (l < hn && heap[l].f < heap[m].f) m = l;
            if (r < hn && heap[r].f < heap[m].f) m = r;
            if (m == k) break;
            HN t = heap[k]; heap[k] = heap[m]; heap[m] = t; k = m;
        }
        int cur = top.i;
        if (closed[cur]) continue;
        closed[cur] = 1;
        if (cur == goal) break;

        int cx = cur % w, cy = cur / w;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                if (!dx && !dy) continue;
                int nx = cx + dx, ny = cy + dy;
                if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                int ni = ny * w + nx;
                if (grid[ni] == 0 || closed[ni]) continue;
                if (dx && dy) {                                  /* no cutting a diagonal through corners */
                    if (grid[cy * w + nx] == 0 || grid[ny * w + cx] == 0) continue;
                }
                float cost = (dx && dy) ? NAV_SQRT2 : 1.0f;
                /* expensive terrain costs more: (255 - value) scales the step up to 2x */
                cost *= 1.0f + (NAV_TRAVEL_MAX - (float)grid[ni]) / NAV_TRAVEL_MAX;
                float ng = g[cur] + cost;
                if (ng < g[ni]) {
                    g[ni] = ng;
                    parent[ni] = cur;
                    heap[hn].f = ng + heur(nx, ny, tx, ty);
                    heap[hn].i = ni;
                    int j = hn++;
                    while (j > 0) {                           /* sift up */
                        int p = (j - 1) / 2;
                        if (heap[p].f <= heap[j].f) break;
                        HN t = heap[p]; heap[p] = heap[j]; heap[j] = t; j = p;
                    }
                }
            }
    }

    int count = 0;
    if (parent[goal] >= 0 || goal == start) {
        int cur = goal, depth = 0;
        while (cur >= 0 && depth < n) { depth++; if (cur == start) break; cur = parent[cur]; }
        if (cur == start) {
            cur = goal;
            int *rev = (int *)malloc((size_t)depth * sizeof(int));
            if (rev) {
                int m = 0;
                while (cur >= 0 && m < depth) { rev[m++] = cur; if (cur == start) break; cur = parent[cur]; }
                for (int i = m - 1; i >= 0 && count < max; --i) out[count++] = rev[i];
                free(rev);
            }
        }
    }
    free(heap); free(g); free(parent); free(closed);
    return count;
}

int nav_clear_line(const uint8_t *grid, int w, int h, float x0, float y0, float x1, float y1, float radius)
{
    if (!grid) return 0;
    float dx = x1 - x0, dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    int steps = (int)(len * 4.0f) + 1;
    float r = radius > 0.0f ? radius : 0.0f;
    for (int s = 0; s <= steps; ++s) {
        float t = (float)s / (float)steps;
        float x = x0 + dx * t, y = y0 + dy * t;
        int ix = (int)floorf(x), iy = (int)floorf(y);
        for (int oy = -(int)r; oy <= (int)r; ++oy)
            for (int ox = -(int)r; ox <= (int)r; ++ox) {
                int nx = ix + ox, ny = iy + oy;
                if (nx < 0 || ny < 0 || nx >= w || ny >= h) return 0;
                if (grid[ny * w + nx] == 0) return 0;
            }
    }
    return 1;
}

int nav_smooth(const uint8_t *grid, int w, int h, float *pts, int n, float radius)
{
    if (!grid || !pts || n < 3) return n;
    int outn = 0;
    float *tmp = (float *)malloc((size_t)n * 2 * sizeof(float));
    if (!tmp) return n;
    tmp[0] = pts[0]; tmp[1] = pts[1];
    outn = 1;
    int i = 0;
    while (i < n - 1) {
        int best = i + 1;
        for (int j = n - 1; j > i + 1; --j)
            if (nav_clear_line(grid, w, h, pts[i * 2], pts[i * 2 + 1], pts[j * 2], pts[j * 2 + 1], radius)) {
                best = j;
                break;
            }
        tmp[outn * 2] = pts[best * 2];
        tmp[outn * 2 + 1] = pts[best * 2 + 1];
        outn++;
        i = best;
    }
    for (int k = 0; k < outn * 2; ++k) pts[k] = tmp[k];
    free(tmp);
    return outn;
}
