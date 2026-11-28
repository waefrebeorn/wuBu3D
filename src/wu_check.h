/* wu_check — module of the wu3d engine (ranges [(30, 39)] of the former single TU). */
#ifndef WU_WU_CHECK_H
#define WU_WU_CHECK_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>


/* ---------------------------------------------------------------- test plumbing */

extern int g_pass, g_fail;

#define CHECK(cond, fmt, ...)                                                  \
    do {                                                                       \
        if (cond) { g_pass++; printf("PASS  " fmt "\n", ##__VA_ARGS__); }      \
        else { g_fail++; printf("FAIL  " fmt "   [%s:%d]\n", ##__VA_ARGS__, __FILE__, __LINE__); } \
    } while (0)

#endif /* WU_WU_CHECK_H */
