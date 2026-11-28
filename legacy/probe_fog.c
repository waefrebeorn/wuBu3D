/* probe_fog.c — Phase 1 step 4b of the devil's-advocate loop: attack the metric, not the demo.
   The engine's fog table is initialised in wu3d's main(). The host (wuapi.c) has a different main(),
   so it may be rendering with a zeroed table. This probe includes the engine and calls the function
   with no main() of the engine's run first — the negative control for that claim. */
#define WU3D_NO_MAIN
#include "wu_frame.h"
#include "wu_shade.h"

int main(void)
{
    printf("exp(-1) via engine table: %.6f  (true value %.6f)\n", fast_exp_neg(1.0f), expf(-1.0f));
    printf("fog factor at density 0.02, z 50: %.6f\n", fast_exp_neg(0.02f * 50.0f * 1.0f));
    return 0;
}
