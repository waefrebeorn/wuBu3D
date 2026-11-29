/* wua_main.c — wu3d_host: run a Lua script against the engine, render a PPM, write the film's soundtrack. */
#include <stdio.h>
#include "wu_math.h"
#include "wu_mesh.h"
#include "wu_scene.h"
#include "wu_layout.h"
#include "wu_camera.h"
#include "wu_frame.h"
#include "wu_film.h"
#include "wu_shade.h"
#include "wu_raster.h"
#include "wu_text.h"
#include "wu_grade.h"
#include "wu_render.h"

#include "wb_lv.h"

#define MAX_LIGHTS 8

#include "wua_engine.h"

void test_film_sky(void);

int main(int argc, char **argv)
{
    printf("wu3d host — C11 engine + Wua %s\n", wb_lv_version());
    test_wua();
    test_abi();
    test_film_sky();
    if (argc > 1) {
        Wu *e = wu_new(540, 960);
        char err[512] = {0};
        if (!wu_run_file(e, argv[1], err, sizeof(err))) {
            fprintf(stderr, "script error: %s\n", err);
            wu_free(e);
            return 1;
        }
        const char *out = argc > 2 ? argv[2] : "/tmp/wu3d_wua.ppm";
        int cov = wu_render_ppm(e, out, 0.15f, 1.35f, 2.6f, 0.0f, 0.95f, -2.4f, 46.0f);
        printf("script %s -> %s (%d px)\n", argv[1], out, cov);
        wu_free(e);
    }
    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
