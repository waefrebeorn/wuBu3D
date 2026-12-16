#ifndef TEST_SCRIPT_H
#define TEST_SCRIPT_H
/* minimal 2-shot test */
#ifndef TOON_SCRIPT_FILE
#define TOON_SCRIPT_FILE "test_script.h"
#endif
#define TOON_SHOT_N 2
#define TOON_W 540
#define TOON_H 960
#define TOON_ENV_RATE 60
#include "toon_shot.h"

static const ToonShot TOON_SHOT[2] = {
    { 1, 1.600f, {0.080f,1.420f,3.307f}, {0.050f,1.250f,-2.200f}, 58.0f, -1.950f,-1.750f, -0.620f,-1.750f, 0.420f, 0.780f,-1.900f, -0.420f, 4, 0, 0, -1, 0.000f, 0, 0.420f, 14.0f, 0.850f, NULL, NULL, NULL, 0, 0, 0, 0, NULL, { 0.0f, 0.0f, 0.0f }, -999.0f, 1 , 0.0f, 0, 0, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f },
    { 1, 1.600f, {0.073f,1.420f,2.095f}, {0.050f,1.250f,-2.200f}, 58.0f, -1.950f,-1.750f, -0.620f,-1.750f, 0.420f, 0.780f,-1.900f, -0.420f, 4, 0, 0, -1, 1.600f, 0, 0.420f, 14.0f, 0.850f, NULL, NULL, NULL, 0, 0, 0, 0, NULL, { 0.0f, 0.0f, 0.0f }, -999.0f, 1 , 0.0f, 0, 0, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f },
};

static const ToonEnvSpan TOON_ENV_SPAN[1] = { { 0, 10 } };
static const float TOON_ENV[10] = { 0,0,0,0,0,0,0,0,0,0 };
#define TOON_CAPTION_N 0
static const ToonCaption TOON_CAPTION[1] = { { "", 0.0f, 0.0f } };

#endif /* TEST_SCRIPT_H */
