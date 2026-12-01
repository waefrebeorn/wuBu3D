/* pace: how long a shot lasts, as a number, from the shot table the film is built from.

   The reference shorts cut far faster than this tree does. A worked example from a Roblox-Blender animation skill
   splits a 5 s opening into four shots with a stated reason for each cut -- 1.25 s a shot. film2 runs 23 shots over
   59.72 s: 2.597 s a shot, one hold at 4.74 s. That is a film that states a fact and then waits.

   This reads the generated header rather than the binary so it measures the table the generator wrote, not a render:
   `{ <panel>, <seconds>f, ... }` per shot. It prints lengths sorted, the mean, the longest hold and how many shots run
   past 3 s (the length at which a still frame stops being a shot and becomes a pause).

   usage: ./pace tools/film2_script.h [max_mean] [max_hold]
   exit:  0 if mean and longest hold are within the limits, 1 if not */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXS 512

static int cmp(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return (x < y) ? -1 : (x > y);
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: pace <script.h> [max_mean] [max_hold]\n"); return 2; }
    const char *path = argv[1];
    float max_mean = (argc > 2) ? (float)atof(argv[2]) : 2.60f;
    float max_hold = (argc > 3) ? (float)atof(argv[3]) : 4.00f;

    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr, "pace: cannot open %s\n", path); return 2; }

    float d[MAXS];
    int n = 0, over3 = 0;
    char line[4096];
    int in_array = 0;
    while (fgets(line, sizeof line, f) && n < MAXS) {
        /* ONLY THE SHOT TABLE. The header also carries caption rows in the same `{ <int>, <float>f,` shape, and a
           first draft that matched on shape alone read 46 "shots" in film2 with a 284 s hold -- the captions. So the
           rows are taken from between `TOON_SHOT[` ... `= {` and its closing `};`, and nowhere else. */
        if (!in_array) {
            if (strstr(line, "TOON_SHOT[") && strstr(line, "= {")) in_array = 1;
            continue;
        }
        if (strstr(line, "};")) break;
        int panel;
        float secs;
        if (sscanf(line, " { %d , %ff ,", &panel, &secs) != 2) continue;
        if (secs <= 0.0f || secs > 600.0f) continue;
        d[n++] = secs;
        if (secs > 3.0f) over3++;
    }
    fclose(f);
    if (!n) { printf("pace: no shots found in %s\n", path); return 2; }

    float sum = 0.0f, mx = d[0];
    for (int i = 0; i < n; ++i) { sum += d[i]; if (d[i] > mx) mx = d[i]; }
    float mean = sum / (float)n;
    qsort(d, (size_t)n, sizeof d[0], cmp);
    float med = d[n / 2];

    printf("pace: %d shots, %.3f s total, mean %.3f s, median %.3f s, longest %.3f s, %d over 3 s\n",
           n, sum, mean, med, mx, over3);
    printf("  shortest %.3f  p90 %.3f\n", d[0], d[(int)(0.9f * (float)(n - 1))]);

    int bad = 0;
    if (mean > max_mean) { printf("  FAIL mean shot %.3f s over %.2f\n", mean, max_mean); bad = 1; }
    if (mx > max_hold) { printf("  FAIL longest hold %.3f s over %.2f\n", mx, max_hold); bad = 1; }
    printf("pace: %s\n", bad ? "FAIL" : "PASS");
    return bad;
}
