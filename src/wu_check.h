/* wu_check — module of the wu3d engine (ranges [(30, 39)] of the former single TU). */
#ifndef WU_WU_CHECK_H
#define WU_WU_CHECK_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>


/* ---------------------------------------------------------------- test plumbing */

extern int g_pass, g_fail;

void check_report(int ok, const char *file, int line, const char *fmt, ...);

/* Two macros, because ISO C requires at least one argument for `...` and 48 call sites pass only a message. `CHECK`
   still takes values to interpolate; `CHECK0` takes a message with no conversions and prints it with "%s", so a
   stray '%' in the text is literal instead of reading an argument that was never passed. */
#define CHECK(cond, fmt, ...) check_report((cond) ? 1 : 0, __FILE__, __LINE__, fmt, __VA_ARGS__)
#define CHECK0(cond, msg)     check_report((cond) ? 1 : 0, __FILE__, __LINE__, "%s", msg)

#endif /* WU_WU_CHECK_H */
