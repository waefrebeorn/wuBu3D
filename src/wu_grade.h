/* wu_grade — module of the wu3d engine (ranges [(1304, 1322)] of the former single TU). */
#ifndef WU_WU_GRADE_H
#define WU_WU_GRADE_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_frame.h"


/* OPAQUE. `Grade` was a two-field struct in this header, passed by value, with four `extern const Grade` presets, so
   every caller could read `g.exposure` and `g.tint` directly — and anything added to a grade later would be a source
   change in every unit that included the header. What a caller needs is a preset and a way to apply it; the fields are
   the module's business. Measured before choosing: 2 fields, 1 translation unit, 6 field accesses — the smallest
   public struct in the tree, which is why it is the one chosen to prove the pattern rather than the one that would
   have been most satisfying to hide. */
typedef struct Grade Grade;

const Grade *grade_day(void);
const Grade *grade_night(void);
const Grade *grade_sunset(void);
const Grade *grade_horror(void);

/* A caller who wants a grade the four presets do not cover builds one and owns it. */
Grade *grade_new(float exposure, V3 tint);
void   grade_free(Grade *g);

/* Read-back, so a test can assert the preset values without reaching into the struct. */
float  grade_exposure(const Grade *g);
V3     grade_tint(const Grade *g);

void grade_pass(Frame *, const Grade *);

#endif /* WU_WU_GRADE_H */
