/* pxhash — the one pixel hash the tools use.

`tools/raster_ref.c` carried its own FNV-1a inline. A second tool needs the same value to compare against the same
baseline, and two copies of a hash constant is exactly the drift that makes two numbers look comparable when they are
not — so it lives here, and both tools include it.
*/
#ifndef WU_PXHASH_H
#define WU_PXHASH_H

#include <stddef.h>
#include <stdint.h>

static inline uint64_t pxhash(const void *p, size_t n)
{
    const unsigned char *b = (const unsigned char *)p;
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < n; ++i) {
        h ^= b[i];
        h *= 1099511628211ULL;
    }
    return h;
}

/* Non-background pixels: a hash alone cannot tell "identical" from "identical and black". */
static inline int pxcovered(const uint8_t *rgb, int w, int h, int bg)
{
    int n = 0;
    for (int i = 0; i < w * h; ++i) {
        int r = rgb[i * 3], g = rgb[i * 3 + 1], b = rgb[i * 3 + 2];
        if (r != bg || g != bg || b != bg) n++;
    }
    return n;
}

#endif /* WU_PXHASH_H */
