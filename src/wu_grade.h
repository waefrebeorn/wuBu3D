/* wu_grade — module of the wu3d engine (ranges [(1304, 1322)] of the former single TU). */
#ifndef WU_WU_GRADE_H
#define WU_WU_GRADE_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_frame.h"


typedef struct { float exposure; V3 tint; } Grade;

void grade_pass(Frame *, Grade);
extern const Grade GRADE_DAY, GRADE_NIGHT, GRADE_SUNSET, GRADE_HORROR;

#endif /* WU_WU_GRADE_H */
