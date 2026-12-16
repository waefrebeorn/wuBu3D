#ifndef TOON_LOOKS_H
#define TOON_LOOKS_H
/* toon_looks.h -- build the two leads (james + wubu) with their looks and blink phases. Returns 1 if both
   actors exist; the caller keeps the diagnostic and the exit. */
#include "toon_actor.h"
int toon_build_cast(Actor **A_out, Actor **B_out);
int toon_pool_init(void);
void toon_cast_bind(const char *tag_a, const char *tag_b, Actor **A, Actor **B);
#endif
