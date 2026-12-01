/* wu_tests.h — the shared harness for the test translation units.

The tests were one 3,402-line function in one file, which made them the largest file in the repo and the one every
change had to load. They are now a harness plus one file per contiguous run of blocks, sharing this header: the same
includes, the same counters, the same helper prototypes.

The include list is deliberately ALL of them. A test file that has to work out which header a symbol comes from is a
test file nobody edits, and one extra `#include` costs less than a build error in a file an agent must read 3,000
lines of to fix.

**This header already existed before the split** and listed the engine modules the tests touched. The generator that
performed the split overwrote it from the .c file's own include block — which had grown by appending modules ad hoc
inside the test body — and that lost `wu_check.h` (the CHECK macro) and `wu_text.h` (the caption calls). The list
below is the original's plus the modules added since, in one place, which is where they should have been all along.
*/
#ifndef WU_WU_TESTS_H
#define WU_WU_TESTS_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "wu_math.h"
#include "wu_mesh.h"
#include "wu_scene.h"
#include "wu_layout.h"
#include "wu_anim.h"
#include "wu_cartoon.h"
#include "wu_logic.h"
#include "wu_camera.h"
#include "wu_frame.h"
#include "wu_shade.h"
#include "wu_raster.h"
#include "wu_text.h"
#include "wu_grade.h"
#include "wu_shadow.h"
#include "wu_ink.h"
#include "wu_render.h"
#include "wu_check.h"
#include "wu_mask.h"

/* added after this header was first written: one list, not an ad-hoc include per test block */
#include "wu_dof.h"
#include "wu_lut.h"
#include "wu_post.h"
#include "wu_skin.h"
#include "wu_vis.h"
#include "wu_cloth.h"
#include "wu_particles.h"
#include "wu_scatter.h"
#include "wu_proc.h"
#include "wu_nav.h"
#include "wu_exr.h"
#include "wu_denoise.h"
#include "wu_grab.h"
#include "wu_sim.h"
#include "wu_brdf.h"
#include "wu_aa.h"
#include "wu_depth.h"
#include "wu_cut.h"
#include "wu_ramp.h"
#include "wu_tex.h"
#include "wu_glow.h"
#include "wu_sheet.h"
#include "wu_y4m.h"
#include "wu_audio.h"
#include "wu_dsp.h"
#include "wu_space.h"
#include "wu_film.h"
#include "wu_light.h"
#include "wu_shutter.h"
#include "wu_ao.h"
#include "wu_sky.h"

Clip make_walk(void);
int guard_slow(StateMachine *, Engine *);
int guard_later(StateMachine *, Engine *);
int cond_true(Engine *, void *);
void act_bump(Engine *, void *);
float run_fixed(int, float, int, long *);
void test_all(void);

extern int g_pass, g_fail;
extern int g_trigger;
extern int cond_flag;

/* Test units split out of a unit that had grown past the ceiling; each is called by its parent, so the suite's order and
   its registration do not change. */
void wu_test_caption_2_b(void);
void wu_test_hierarchy_0_b(void);
void wu_test_ramp_6_b(void);
void wu_test_mesh_4_b(void);
void wu_test_y4m_7_a_tail(void);
void wu_test_y4m_7_b_tail(void);
void wu_test_ramp_6_tail(void);
void wu_test_hierarchy_0_tail(void);
void wu_test_caption_2_tail(void);
void wu_test_mesh_4_tail(void);
void wu_test_plan_35(void);   /* item 30: the sampling plan comes out of the cut */
void wu_test_mask_41(void);   /* item 41: who owns a mask pixel when two bodies are in one frame */

#endif /* WU_WU_TESTS_H */
