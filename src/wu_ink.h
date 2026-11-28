/* wu_ink — module of the wu3d engine (ranges [(1415, 1455)] of the former single TU). */
#ifndef WU_WU_INK_H
#define WU_WU_INK_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_frame.h"



float ink_weight_at(const Frame *, float );
int ink_pass(Frame *, float , float , float);

#endif /* WU_WU_INK_H */
