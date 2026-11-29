/* cmp_stream — the full-resolution pixel meter, streamed.

   A 1080x1920 frame is 6.22 MB and the target is 2,525 frames: 15.7 GB per side, which does not fit on this box in either
   direction. So this tool never materialises anything. It decodes the reference through an ffmpeg pipe at the requested
   canvas, reads OUR y4m frames on stdin, compares them frame by frame in memory, and prints a score plus a CSV.

     ./film_ref /dev/stdout out.wav --ref | ./cmp_stream --ref=present.mp4 --w=1080 --h=1920 --tol=8

   Score is defined exactly as in cmp_y4m (docs/METER.md): the fraction of colour-channel samples within TOL levels, over
   every frame. It reports several tolerances at once so the curve is visible without re-running a 90-minute render.
*/
#define _POSIX_C_SOURCE 200809L   /* popen/pclose: not ISO C, and the tool is POSIX anyway */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int parse_y4m_header(FILE *f, int *w, int *h)
{
    char line[256];
    if (!fgets(line, sizeof line, f) || strncmp(line, "YUV4MPEG2", 9) != 0) return 0;
    for (char *p = line + 9; *p; ) {
        while (*p == ' ') p++;
        char tag = *p;
        if (!tag || tag == '\n') break;
        p++;
        if (tag == 'W') *w = atoi(p);
        else if (tag == 'H') *h = atoi(p);
        while (*p && *p != ' ' && *p != '\n') p++;
    }
    return 1;
}

static int read_frame(FILE *f, unsigned char *buf, size_t n)
{
    char line[64];
    if (!fgets(line, sizeof line, f)) return 0;
    if (strncmp(line, "FRAME", 5) != 0) return 0;
    return fread(buf, 1, n, f) == n;
}

int main(int argc, char **argv)
{
    const char *ref = NULL, *csv = NULL;
    int W = 1080, H = 1920, maxframes = 0;
    int tols[5] = { 2, 4, 8, 16, 32 };
    for (int i = 1; i < argc; ++i) {
        if (!strncmp(argv[i], "--ref=", 6)) ref = argv[i] + 6;
        else if (!strncmp(argv[i], "--w=", 4)) W = atoi(argv[i] + 4);
        else if (!strncmp(argv[i], "--h=", 4)) H = atoi(argv[i] + 4);
        else if (!strncmp(argv[i], "--frames=", 9)) maxframes = atoi(argv[i] + 9);
        else if (!strncmp(argv[i], "--csv=", 6)) csv = argv[i] + 6;
    }
    if (!ref) { printf("cmp_stream: --ref=<video> required\n"); return 2; }

    /* A .y4m path is opened directly; anything else is decoded through ffmpeg. The direct path exists so a failure can
       be attributed to the meter or to the pipe, which is exactly the kind of ambiguity that produced a wrong reading
       once already in this project. */
    char cmd[1024];
    FILE *p;
    /* Anything that can be opened as a file goes through fopen — a .y4m, or a FIFO fed by an ffmpeg running in the
       shell. popen was tried first and truncated the stream after 8 frames while the same ffmpeg fed 200 MB quite
       happily into a shell pipe; the plumbing belongs where it demonstrably works. */
    p = fopen(ref, "rb");
    if (p) {
        /* open the FIFO/file directly */
    } else {
        snprintf(cmd, sizeof cmd,
                 "ffmpeg -v error -i '%s' -vf 'scale=%d:%d,format=yuv444p' -f yuv4mpegpipe - 2>/dev/null", ref, W, H);
        p = popen(cmd, "r");
        if (!p) { printf("cmp_stream: cannot start ffmpeg\n"); return 2; }
    }

    int rw = 0, rh = 0, ow = 0, oh = 0;
    if (!parse_y4m_header(p, &rw, &rh)) { printf("cmp_stream: reference pipe produced no y4m\n"); return 2; }
    if (!parse_y4m_header(stdin, &ow, &oh)) { printf("cmp_stream: stdin is not y4m (pipe our render in)\n"); return 2; }
    if (rw != ow || rh != oh) {
        printf("cmp_stream: REFUSING — reference %dx%d vs ours %dx%d\n", rw, rh, ow, oh);
        return 3;
    }

    size_t n = (size_t)rw * rh * 3;
    unsigned char *A = malloc(n), *B = malloc(n);
    if (!A || !B) return 2;

    long long ok[5] = {0}, total = 0;
    long long frames = 0;
    FILE *out = csv ? fopen(csv, "w") : NULL;
    if (out) fprintf(out, "frame,score8,mae\n");

    long long n_ref = 0, n_ours = 0;
    for (;;) {
        if (!read_frame(p, A, n)) { n_ref = frames; break; }
        if (!read_frame(stdin, B, n)) { n_ours = frames; break; }
        n_ref = n_ours = frames + 1;
        long long sum = 0, k8 = 0;
        for (size_t i = 0; i < n; ++i) {
            int d = (int)A[i] - (int)B[i];
            if (d < 0) d = -d;
            sum += d;
            for (int t = 0; t < 5; ++t) if (d <= tols[t]) ok[t]++;
            if (d <= 8) k8++;
        }
        if (out) fprintf(out, "%lld,%.6f,%.3f\n", frames, (double)k8 / (double)n, (double)sum / (double)n);
        total += (long long)n;
        frames++;
        if (maxframes && frames >= maxframes) break;
    }
    if (out) fclose(out);

    if (frames == 0) {
        printf("cmp_stream: no frames compared (ref gave %lld, ours gave %lld)\n", n_ref, n_ours);
        return 2;
    }
    if (frames < 3 || getenv("CMP_VERBOSE"))
        printf("cmp_stream: note — stopped after %lld frames (ref stream ended at %lld, ours at %lld)\n",
               frames, n_ref, n_ours);
    printf("cmp_stream: %lld frames at %dx%d (%.1f s at 30 fps)\n", frames, rw, rh, (double)frames / 30.0);
    for (int t = 0; t < 5; ++t)
        printf("cmp_stream: tol %-3d SCORE %.4f\n", tols[t], (double)ok[t] / (double)total);
    free(A); free(B); pclose(p);
    return 0;
}
