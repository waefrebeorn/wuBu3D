#include "wu_check.h"

#include <stdarg.h>
#include <stdio.h>

/* The report lives in a function rather than in the macro for two reasons: `printf("PASS  " fmt, ##__VA_ARGS__)`
   relied on a GNU extension (comma elision) and on every call passing at least one variadic argument, which ISO C
   requires and 48 call sites did not. A printf-style function takes a va_list and has neither problem. The printed
   bytes are unchanged — prefix, the caller's format, then the suffix. */
void check_report(int ok, const char *file, int line, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    if (ok) {
        g_pass++;
        fputs("PASS  ", stdout);
        vprintf(fmt, ap);
        fputc('\n', stdout);
    } else {
        g_fail++;
        fputs("FAIL  ", stdout);
        vprintf(fmt, ap);
        printf("   [%s:%d]\n", file, line);
    }
    va_end(ap);
}
