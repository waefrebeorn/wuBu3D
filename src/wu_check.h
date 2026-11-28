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

/* ONE macro, and it takes zero or more values.
   ISO C forbids an empty `__VA_ARGS__`, so the old pair made `CHECK(cond, "message")` a compile error and left every
   caller to remember `CHECK0` — which cost SEVEN separate builds across this project, each one a fresh attempt to write
   the obvious line. The fix is not another reminder: prefixing the format with "" makes the empty case the empty string
   literal, valid ISO C11 with no GNU `, ##__VA_ARGS__`:
       CHECK(c, "plain message")      -> check_report(..., "" "plain message")
       CHECK(c, "value %d", v)        -> check_report(..., "" "value %d", v)
   `CHECK0` survives as an alias because 48 call sites use it, but no new one should. */
#define CHECK(cond, ...)  check_report((cond) ? 1 : 0, __FILE__, __LINE__, "" __VA_ARGS__)
#define CHECK0(cond, msg) check_report((cond) ? 1 : 0, __FILE__, __LINE__, "%s", msg)

#endif /* WU_WU_CHECK_H */
