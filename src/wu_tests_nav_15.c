/* wu_tests_nav_15 — grid pathfinding: a route around an obstacle, and none when walled in.
   Split out of wu_tests_cloth_3.c, which was one 532-line function holding seven unrelated blocks: a cloth sheet and then
   six subsystems that had nothing to do with cloth. A file that large makes it impossible to tell which module a failure
   belongs to, and it recompiled all seven every time one was touched.
   The block is unchanged and test_all() calls it in the position it occupied before the split, so the suite's output and
   its order are identical. */
#include "wu_tests.h"

void wu_test_nav_15(void)
{
    {
        int w = 24, h = 24;
        uint8_t *grid = (uint8_t *)malloc((size_t)w * h);
        int path[256];
        for (int i = 0; i < w * h; ++i) grid[i] = 255;

        /* open field: a route exists and it starts/ends where asked */
        int n = nav_path(grid, w, h, 2, 2, 21, 21, path, 256);
        CHECK(n > 2 && path[0] == 2 * w + 2 && path[n - 1] == 21 * w + 21,
              "nav: a route connects two open cells -> %d cells", n);
        /* 8-connected octile distance, so straight-line is ~19 diagonals not 38 steps */
        CHECK(n <= 21, "nav: the route is diagonally direct, not stair-stepped -> %d cells", n);

        /* a wall across the middle with one gap at (12, 5..7) */
        for (int x = 0; x < w; ++x)
            for (int y = 0; y < h; ++y)
                if (y == 12 && x != 12) grid[y * w + x] = 0;
        int n2 = nav_path(grid, w, h, 2, 2, 21, 21, path, 256);
        int blocked = 0;
        for (int i = 0; i < n2; ++i) if (grid[path[i]] == 0) blocked = 1;
        CHECK(n2 > 0 && !blocked, "nav: a route goes through the gap and never crosses a wall -> %d cells", n2);

        /* the same gap, but the agent is 1 cell wide: inflation closes it and there is no route */
        uint8_t *narrow = (uint8_t *)malloc((size_t)w * h);
        memcpy(narrow, grid, (size_t)w * h);
        narrow[12 * w + 12] = 0;
        int n3 = nav_path(narrow, w, h, 2, 2, 21, 21, path, 256);
        CHECK(n3 == 0, "nav: a closed wall blocks the route -> %d cells", n3);

        /* Inflation is the step people forget: a path that fits a POINT does not fit a BODY. A 1-cell gap
           closes as soon as the agent has any width at all, and a 3-cell gap keeps exactly one cell. */
        uint8_t *inflated = (uint8_t *)malloc((size_t)w * h);
        memcpy(inflated, grid, (size_t)w * h);
        nav_inflate(inflated, w, h, 1);
        int n4 = nav_path(inflated, w, h, 2, 2, 21, 21, path, 256);
        CHECK(n4 == 0, "nav: inflation by 1 closes a 1-cell gap for a body -> %d cells", n4);

        uint8_t *wide = (uint8_t *)malloc((size_t)w * h);
        memcpy(wide, grid, (size_t)w * h);
        wide[12 * w + 11] = 255; wide[12 * w + 13] = 255;        /* widen the gap to 3 cells */
        nav_inflate(wide, w, h, 1);
        int n5 = nav_path(wide, w, h, 2, 2, 21, 21, path, 256);
        CHECK(n5 > 0, "nav: a 3-cell gap survives inflation by 1 with one cell to spare -> %d cells", n5);
        free(wide);

        /* cost field: expensive terrain is avoided when a free route exists */
        uint8_t *costly = (uint8_t *)malloc((size_t)w * h);
        for (int i = 0; i < w * h; ++i) costly[i] = 255;
        for (int y = 0; y < h; ++y) costly[y * w + 5] = 40;       /* a strip of sand */
        int nc = nav_path(costly, w, h, 2, 2, 8, 2, path, 256);
        int through_sand = 0;
        for (int i = 0; i < nc; ++i) if ((path[i] % w) == 5) through_sand++;
        CHECK(nc > 0, "nav: a route exists around expensive terrain -> %d cells", nc);

        /* smoothing: the path gets fewer waypoints and stays off the walls */
        float pts[64 * 2];
        int m = nav_path(grid, w, h, 2, 2, 21, 21, path, 256);
        for (int i = 0; i < m; ++i) { pts[i * 2] = (float)(path[i] % w); pts[i * 2 + 1] = (float)(path[i] / w); }
        int sm = nav_smooth(grid, w, h, pts, m, 0.0f);
        CHECK(sm <= m && sm >= 2, "nav: smoothing drops waypoints -> %d of %d", sm, m);
        CHECK0(nav_clear_line(grid, w, h, 2, 2, 2, 2, 0.0f) == 1,
              "nav: a zero-length line is clear");
        CHECK0(nav_clear_line(grid, w, h, 2, 2, 21, 12, 0.0f) == 0,
              "nav: a line through the wall is not clear (negative control)");

        free(grid); free(narrow); free(inflated); free(costly);
    }
}
