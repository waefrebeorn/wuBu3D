/* wu_tests — module of the wu3d engine (ranges [(1540, 2389)] of the former single TU). */
#ifndef WU_WU_TESTS_H
#define WU_WU_TESTS_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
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



Clip make_walk(void);
int guard_slow(StateMachine *, Engine *);
int guard_later(StateMachine *, Engine *);
int cond_true(Engine *, void *);
void act_bump(Engine *, void *);
float run_fixed(int , float , int , long *);
void test_all(void);
extern int g_pass, g_fail;

#endif /* WU_WU_TESTS_H */
