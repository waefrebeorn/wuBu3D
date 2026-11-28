/* wu_main — module of the wu3d engine (ranges [(2664, 2774)] of the former single TU). */
#ifndef WU_WU_MAIN_H
#define WU_WU_MAIN_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_mesh.h"
#include "wu_scene.h"
#include "wu_camera.h"
#include "wu_frame.h"
#include "wu_text.h"
#include "wu_grade.h"
#include "wu_render.h"
#include "wu_dof.h"
#include "wu_shadow.h"
#include "wu_ink.h"
#include "wu_check.h"
/* wu_tests.h was included here, which made the application entry point depend on the test harness and, through it,
   on 49 engine headers. A shipping binary has no business including its own test suite; whatever wu_main.c needs, it
   includes itself. Measured with `gcc -E -H`: a unit including wu_main.h alone pulled 50 project headers before. */



void render_demo(void);
int main(int , char **);

#endif /* WU_WU_MAIN_H */
