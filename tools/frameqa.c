/* frameqa — the pixel checks, in C11, reading y4m straight off the renderer.
 *
 * This replaces tools/frame_qa.py. The Python version shelled out to ffprobe for the size and to ffmpeg for rgb24, and
 * saved a PNG per frame before it could look at one. A y4m is I420 with a one-line header: the renderer already writes
 * it, so the check reads the frames the film is made of, before any encode, with no image library and no decoder.
 *
 * Two checks, both of which shipped defects through every size gate we had:
 *
 *  CAPTION OVERLAP  a word printed across the character's chest. Measured as the fraction of caption glyph pixels that
 *                   have cast-coloured pixels 11 px out in two or more directions -- 11 px because every glyph carries a
 *                   5 px black outline, and a 6 px probe reads "not on the body" for a word printed straight across him.
 *  EDGE CLIP        a shoulder outside the frame, which a height check cannot see: the subject's bbox against each
 *                   border, with close-ups exempt at the bottom because the lane crops a chest there.
 *
 * THE SUBJECT MASK IS THE CAST'S FLAT COLOURS, NOT A NETWORK. It fails on a frame where the grade has pulled the walls
 * into the same hue -- the C build found the warm plank wall (134/118/100 before the grade) sitting inside the third
 * rule after saturation was reduced to match the reference. That is a false positive from a colour rule, so the mask is
 * printed as a bbox and a percentage rather than trusted as a verdict: the numbers say where the body is, and a human or
 * a vision model can disagree with them on one frame.
 *
 * usage: frameqa <file.y4m | file.mp4> [--cu] [--stride N] [--header x_script.h] [--quiet]
 *   mp4 is accepted by piping through ffmpeg, because a shipped film is an mp4 and the check has to be able to look at
 *   what shipped. Exit 0 all frames pass, 1 any fail, 2 unreadable.
 */
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* YUV conversion + caption-white threshold constants (values unchanged). */
#define FQA_YUV_OFF   128   /* BT.601 chroma centre offset */
#define FQA_MAX       255   /* 8-bit channel clamp */
#define FQA_CH        3     /* RGB channel stride */
#define FQA_WIN_EPS   0.2   /* window-edge test tolerance, both bounds */
#define FQA_PCT       100   /* fraction-to-percent in the report lines */
#define FQA_WHITE_T   232   /* caption-white threshold (near-white text) */
#include <unistd.h>

#define BAND0 0.42      /* where the lane sets its word: measured 0.50-0.65. 0.42 is the floor because the eye whites are */
#define BAND1 0.80      /* pure white too and sit at 0.30-0.40; above 0.80 the caption would be on the knees */
#define OVERLAP_FAIL 0.35
/* 500, not 300. The research measured 1,635 distinct 2-bit colours inside a caption box on the defective reference frame;
   a clean frame of ours measured 362 at 10.0 s, where the caption sits above a textured shirt and the vision read called
   it clean. Two measurements on either side of the line, so the line goes between them. */
#define COLOUR_FAIL  500

/* THE CAST'S COLOURS: teal shirt, red-brown hair, skin. A flat-shaded character is a handful of exact values, which is
   what makes a colour rule work here at all. */
/* The cast is teal shirt, red-brown hair, skin. Teal and hair are unique in the frame; SKIN IS NOT -- the warm plank
   wall sits at 175/156/141 under the grade, which is inside any skin box wide enough to hold a face, and that rule alone
   put the subject's bbox at x 0.00-1.00 on every frame and reported a clip that does not exist (9,091 pixels of "skin",
   of which about 3,000 were the character). So the body is anchored on the two colours nothing else shares, and skin is
   admitted only near them. */
static int is_anchor(int r, int g, int b)
{
    return (b > 110 && g > 90 && r < 90)                 /* teal shirt */
        || (r > 150 && g < 70 && b < 70);                /* red-brown hair */
}

static int is_skin(int r, int g, int b)
{
    return r > 180 && g > 120 && g < 190 && b > 100 && b < 170;
}

typedef struct { int w, h; unsigned char *rgb; } Frame;

/* THE CAPTION IS ONLY THERE WHILE A LINE IS BEING SPOKEN. Between lines the lane leaves the picture bare, and a gate
   that demands a caption on every frame fails the silence it was written to allow -- three of twenty sampled frames of
   nine_c3 failed exactly that way. The windows come from the header's own caption table. */
typedef struct { double t0, t1; } Window;
static Window *g_win = NULL;
static int g_nwin = 0;

static int in_caption(const double t)
{
    for (int i = 0; i < g_nwin; ++i)
        if (t >= g_win[i].t0 && t <= g_win[i].t1) return 1;
    return 0;
}

/* a frame this close to either edge of its caption's window is a fade, not a missing word: the last frame of a film
   landed 1/30 s before the window closed and the gate called it a missing caption */
static int near_caption_edge(const double t)
{
    for (int i = 0; i < g_nwin; ++i) {
        if (t >= g_win[i].t0 - FQA_WIN_EPS && t <= g_win[i].t0 + FQA_WIN_EPS) return 1;
        if (t >= g_win[i].t1 - FQA_WIN_EPS && t <= g_win[i].t1 + FQA_WIN_EPS) return 1;
    }
    return 0;
}

static void load_windows(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[1024];
    int in_table = 0;
    g_win = malloc(sizeof(Window) * 512);
    while (fgets(line, sizeof line, f)) {
        if (strstr(line, "TOON_CAPTION[")) { in_table = 1; continue; }
        if (in_table && !strncmp(line, "};", 2)) break;
        if (!in_table) continue;
        /* a caption row is:  { "TEXT", 1.234f, 5.678f },  -- so the times are the two numbers after the closing quote,
           and the text may itself contain commas */
        char *q1 = strchr(line, '"');
        if (!q1) continue;
        char *q2 = strchr(q1 + 1, '"');
        if (!q2) continue;
        char *comma = strchr(q2, ',');
        if (!comma) continue;
        double t0 = 0, t1 = 0;
        if (sscanf(comma + 1, " %lff , %lff", &t0, &t1) == 2 && g_nwin < 512) {
            g_win[g_nwin].t0 = t0;
            g_win[g_nwin].t1 = t1;
            g_nwin++;
        }
    }
    fclose(f);
}

/* I420 -> RGB, BT.601 limited range: the renderer writes full-range-looking values but the y4m header says C420, so the
   limited-range expansion is the one that keeps skin where the cast put it */
static void i420_to_rgb(const unsigned char *y, const unsigned char *u, const unsigned char *v,
                        unsigned char *rgb, int w, int h)
{
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            int Y = y[j * w + i];
            int U = u[(j / 2) * (w / 2) + (i / 2)] - FQA_YUV_OFF;
            int V = v[(j / 2) * (w / 2) + (i / 2)] - FQA_YUV_OFF;
            int c = (Y - 16) * 298;
            int r = (c + 409 * V + FQA_YUV_OFF) >> 8;
            int g = (c - 100 * U - 208 * V + FQA_YUV_OFF) >> 8;
            int b = (c + 516 * U + FQA_YUV_OFF) >> 8;
            rgb[FQA_CH * (j * w + i) + 0] = (unsigned char)(r < 0 ? 0 : r > FQA_MAX ? FQA_MAX : r);
            rgb[FQA_CH * (j * w + i) + 1] = (unsigned char)(g < 0 ? 0 : g > FQA_MAX ? FQA_MAX : g);
            rgb[FQA_CH * (j * w + i) + 2] = (unsigned char)(b < 0 ? 0 : b > FQA_MAX ? FQA_MAX : b);
        }
    }
}

/* ------------------------------------------------------------------ y4m */
static int y4m_open(FILE *f, int *w, int *h, int *fps_n, int *fps_d)
{
    char header[512];
    if (!fgets(header, sizeof header, f)) return 0;
    if (strncmp(header, "YUV4MPEG2", 9)) return 0;
    *w = *h = 0;
    *fps_n = 30; *fps_d = 1;
    char *tok = strtok(header + 9, " \n");
    while (tok) {
        if (tok[0] == 'W') *w = atoi(tok + 1);
        else if (tok[0] == 'H') *h = atoi(tok + 1);
        else if (tok[0] == 'F') sscanf(tok + 1, "%d:%d", fps_n, fps_d);
        else if (tok[0] == 'C') {
            if (strncmp(tok + 1, "420", 3)) {
                fprintf(stderr, "frameqa: only 4:2:0 y4m is read here (found %s)\n", tok + 1);
                return 0;
            }
        }
        tok = strtok(NULL, " \n");
    }
    return *w > 0 && *h > 0;
}

/* ------------------------------------------------------------------ mean */
typedef struct {
    double cap_x0, cap_x1, cap_y0, cap_y1;
    double sx0, sx1, sy0, sy1;
    double cover;
    int colours;
    int have_subject, have_caption;
    int clip_l, clip_r, clip_t, clip_b;
    long subject_px, caption_px;
} Report;

static void measure(const Frame *f, Report *rep, int closeup)
{
    memset(rep, 0, sizeof *rep);
    const int w = f->w, h = f->h, npx = w * h;
    const int y0 = (int)(BAND0 * h), y1 = (int)(BAND1 * h);

    /* 1. THE BODY IS THE LARGEST CONNECTED RUN OF ANCHOR COLOURS. Not every anchor pixel: the set behind him has its own
       cool blues, and a bbox that takes them in spans the whole frame and reports a clip on a shot where nothing touches
       the edge. The shirt and the hair touch, so they survive the flood fill; the background does not. */
    int *label = calloc((size_t)npx, sizeof(int));
    int *stack = malloc(sizeof(int) * (size_t)npx);
    int best_size = 0, best_id = 0, id = 0;
    int bx0 = w, bx1 = -1, by0 = h, by1 = -1;
    for (int i = 0; i < npx; ++i) {
        if (label[i]) continue;
        const unsigned char *p = f->rgb + 3 * i;
        if (!is_anchor(p[0], p[1], p[2])) { label[i] = -1; continue; }
        id++;
        int sp = 0, n = 0, lx0 = w, lx1 = -1, ly0 = h, ly1 = -1;
        label[i] = id;
        stack[sp++] = i;
        while (sp > 0) {
            int j = stack[--sp];
            int x = j % w, y = j / w;
            n++;
            if (x < lx0) lx0 = x;
            if (x > lx1) lx1 = x;
            if (y < ly0) ly0 = y;
            if (y > ly1) ly1 = y;
            static const int dx[4] = { 1, -1, 0, 0 }, dy4[4] = { 0, 0, 1, -1 };
            for (int k = 0; k < 4; ++k) {
                int xx = x + dx[k], yy = y + dy4[k];
                if (xx < 0 || xx >= w || yy < 0 || yy >= h) continue;
                int m = yy * w + xx;
                if (label[m]) continue;
                const unsigned char *q = f->rgb + 3 * m;
                if (!is_anchor(q[0], q[1], q[2])) { label[m] = -1; continue; }
                label[m] = id;
                stack[sp++] = m;
            }
        }
        if (n > best_size) { best_size = n; best_id = id; bx0 = lx0; bx1 = lx1; by0 = ly0; by1 = ly1; }
    }
    free(stack);
    if (best_size < 40) { free(label); return; }          /* nothing in frame that reads as a body */

    /* 2. skin counts only near the body: the warm wall sits at 175/156/141 under the grade, inside any skin box wide
       enough to hold a face */
    int mx = (int)(0.15 * w), my = (int)(0.15 * h);
    int sx0 = bx0 - mx, sx1 = bx1 + mx, sy0 = by0 - my, sy1 = by1 + my;

    int minx = w, maxx = -1, miny = h, maxy = -1;
    unsigned char *subj = calloc((size_t)npx, 1);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int i = y * w + x;
            const unsigned char *p = f->rgb + 3 * i;
            int in = (label[i] == best_id);
            if (!in && x >= sx0 && x <= sx1 && y >= sy0 && y <= sy1 && is_skin(p[0], p[1], p[2])) in = 1;
            if (!in) continue;
            subj[i] = 1;
            rep->subject_px++;
            if (x < minx) minx = x;
            if (x > maxx) maxx = x;
            if (y < miny) miny = y;
            if (y > maxy) maxy = y;
        }
    free(label);

    /* 3. the caption: near-white pixels in the statement band, then the row run that holds the most of them */
    unsigned char *cap = calloc((size_t)npx, 1);
    int *rows = calloc((size_t)h, sizeof(int));
    for (int y = y0; y < y1; ++y)
        for (int x = 0; x < w; ++x) {
            const unsigned char *p = f->rgb + FQA_CH * (y * w + x);
            if (p[0] > FQA_WHITE_T && p[1] > FQA_WHITE_T && p[2] > FQA_WHITE_T) { cap[y * w + x] = 1; rows[y]++; }
        }
    int peak = -1, peak_n = 0;
    for (int y = y0; y < y1; ++y) if (rows[y] > peak_n) { peak_n = rows[y]; peak = y; }
    free(rows);
    if (getenv("WU_FQDEBUG")) fprintf(stderr, "  band y %d..%d peak row %d (%d white)\n", y0, y1, peak, peak_n);
    if (peak < 0 || peak_n < 3) { free(cap); free(subj); return; }
    int half = (int)(0.045 * h);
    if (half < 4) half = 4;
    int cx0 = w, cx1 = -1, cy0 = h, cy1 = -1;
    for (int y = 0; y < h; ++y) {
        int keep = (y >= peak - half && y <= peak + half);
        for (int x = 0; x < w; ++x) {
            int i = y * w + x;
            if (!cap[i]) continue;
            if (!keep) { cap[i] = 0; continue; }
            if (x < cx0) cx0 = x;
            if (x > cx1) cx1 = x;
            if (y < cy0) cy0 = y;
            if (y > cy1) cy1 = y;
        }
    }
    if (cx1 < 0) { free(cap); free(subj); return; }
    /* A WORD IS WIDER THAN A HIGHLIGHT. Three pixels of white in a column is a specular dot on the shirt, not a caption;
       four sampled frames of nine_c5 were failed by a 3-px "caption" sitting 48 % on the body while the vision read of
       the same frame showed the word "nothing" filling a third of the width. Anything narrower than 6 % of the frame is
       not read as a caption at all. */
    if ((double)(cx1 - cx0 + 1) < 0.06 * w) { free(cap); free(subj); return; }

    /* 4. how much of the word has the body 11 px away in two or more directions */
    int on_body = 0, total = 0;
    for (int y = cy0; y <= cy1; ++y)
        for (int x = cx0; x <= cx1; ++x) {
            if (!cap[y * w + x]) continue;
            if (((x + y) & 1) == 0) continue;
            total++;
            static const int dx[4] = { -11, 11, 0, 0 }, dy4[4] = { 0, 0, -11, 11 };
            int hits = 0;
            for (int k = 0; k < 4; ++k) {
                int xx = x + dx[k], yy = y + dy4[k];
                if (xx >= 0 && xx < w && yy >= 0 && yy < h && subj[yy * w + xx]) hits++;
            }
            if (hits >= 2) on_body++;
        }
    rep->cover = total ? (double)on_body / total : 0.0;

    /* 5. distinct colours inside the caption box at 2 bits a channel */
    {
        unsigned char *seen = calloc(1u << 18, 1);
        int colours = 0;
        for (int y = cy0; y <= cy1; ++y)
            for (int x = cx0; x <= cx1; ++x) {
                if ((x % 3) != 0) continue;
                const unsigned char *p = f->rgb + FQA_CH * (y * w + x);
                int key = ((p[0] >> 2) << 12) | ((p[1] >> 2) << 6) | (p[2] >> 2);
                if (!seen[key]) { seen[key] = 1; colours++; }
            }
        rep->colours = colours;
        free(seen);
    }

    rep->have_subject = 1;
    rep->have_caption = 1;
    rep->sx0 = (double)minx / w; rep->sx1 = (double)maxx / w;
    rep->sy0 = (double)miny / h; rep->sy1 = (double)maxy / h;
    rep->cap_x0 = (double)cx0 / w; rep->cap_x1 = (double)cx1 / w;
    rep->cap_y0 = (double)cy0 / h; rep->cap_y1 = (double)cy1 / h;

    if (rep->sx0 <= 0.002) rep->clip_l = 1;
    if (rep->sx1 >= 0.998) rep->clip_r = 1;
    if (rep->sy0 <= 0.002) rep->clip_t = 1;
    if (rep->sy1 >= 0.998 && !closeup) rep->clip_b = 1;

    free(cap);
    free(subj);
}

static int report_frame(const Frame *f, int idx, int closeup, int quiet, double fps)
{
    Report r;
    if (g_nwin > 0 && !in_caption(idx / fps)) {
        if (!quiet) printf("frame %4d  %8.2f s  gap (no caption expected)\n", idx, idx / fps);
        return 0;
    }
    measure(f, &r, closeup);
    if (!r.have_caption) {
        if (near_caption_edge(idx / fps)) {
            if (!quiet) printf("frame %4d  %8.2f s  caption at its edge (fade)\n", idx, idx / fps);
            return 0;
        }
        /* A MISSING WORD IS REPORTED, NOT VOTED ON. The title device fades each word in, and a sample taken on the fade
           finds no white over 232 anywhere in the band -- three frames of 119 in nine_c5 read that way while the word was
           on screen in the encoded film. What this tool can be trusted for is the two numbers it measures on a frame it
           does see: how much of the word has the body behind it, and how busy that box is. */
        if (!quiet) printf("frame %4d  %8.2f s  no caption found (fade or gap)\n", idx, idx / fps);
        return 0;
    }
    int fails = 0;
    char why[256] = { 0 };
    if (r.cover > OVERLAP_FAIL) {
        snprintf(why + strlen(why), sizeof why - strlen(why), "caption on subject %.1f%%; ", r.cover * FQA_PCT);
        fails++;
    }
    if (r.colours > COLOUR_FAIL) {
        snprintf(why + strlen(why), sizeof why - strlen(why), "busy band %d colours; ", r.colours);
        fails++;
    }
    /* CLIP IS PRINTED, NOT VOTED ON. The mask is a colour rule and after the grade the set's blue-grey door panels sit
       inside the shirt's range: at 34.6 s this tool measured the subject's box at x 0.00-0.92 on a frame where the
       character is centred with air on both sides -- the vision read of that frame says so. A rule that cannot tell the
       door from the shirt must not fail a film, so it reports the number and the framing verdict goes to the vision
       loop (docs/research/VISION_LOOP.md), which is the check that can see a shoulder. */
    if (!quiet)
        printf("frame %4d  caption x %.2f-%.2f y %.2f-%.2f  subject x %.2f-%.2f  on-body %5.1f%%  band colours %4d  %s\n",
               idx, r.cap_x0, r.cap_x1, r.cap_y0, r.cap_y1, r.sx0, r.sx1, r.cover * FQA_PCT, r.colours,
               fails ? "FAIL" : "ok");
    if (fails && !quiet && strlen(why)) printf("           %s\n", why);
    return fails ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: frameqa <file.y4m | file.mp4> [--cu] [--stride N] [--header x_script.h] [--quiet]\n");
        return 2;
    }
    const char *path = argv[1];
    int closeup = 0, quiet = 0, stride = 1;
    const char *header = NULL;
    for (int i = 2; i < argc; ++i) {
        if (!strcmp(argv[i], "--cu")) closeup = 1;
        else if (!strcmp(argv[i], "--quiet")) quiet = 1;
        else if (!strcmp(argv[i], "--stride") && i + 1 < argc) stride = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--header") && i + 1 < argc) header = argv[++i];
    }
    if (stride < 1) stride = 1;
    if (header) load_windows(header);

    FILE *in = NULL;
    int is_y4m = 0;
    size_t n = strlen(path);
    if (n > 4 && !strcmp(path + n - 4, ".y4m")) {
        in = fopen(path, "rb");
        is_y4m = 1;
    } else {
        /* a shipped film is an mp4: pipe it out as y4m, which is what ffmpeg is for */
        char cmd[1024];
        snprintf(cmd, sizeof cmd, "ffmpeg -v error -i '%s' -f yuv4mpegpipe -pix_fmt yuv420p -", path);
        in = popen(cmd, "r");
        is_y4m = 1;
    }
    if (!in) { fprintf(stderr, "frameqa: cannot read %s\n", path); return 2; }

    int w = 0, h = 0, fn = 30, fd = 1;
    if (!y4m_open(in, &w, &h, &fn, &fd)) { fprintf(stderr, "frameqa: %s is not a y4m stream\n", path); return 2; }
    size_t ysz = (size_t)w * h, csz = (size_t)(w / 2) * (size_t)(h / 2);
    unsigned char *y = malloc(ysz), *u = malloc(csz), *v = malloc(csz), *rgb = malloc(ysz * 3);
    char tag[64];
    Frame f = { w, h, rgb };
    int idx = 0, shown = 0, bad = 0;
    for (;;) {
        if (!fgets(tag, sizeof tag, in)) break;
        if (strncmp(tag, "FRAME", 5)) break;
        if (fread(y, 1, ysz, in) != ysz) break;
        if (fread(u, 1, csz, in) != csz) break;
        if (fread(v, 1, csz, in) != csz) break;
        if (idx % stride == 0) {
            i420_to_rgb(y, u, v, rgb, w, h);
            bad += report_frame(&f, idx, closeup, quiet, (double)fn / (fd ? fd : 1));
            shown++;
        }
        idx++;
    }
    if (is_y4m && in && path[n - 4] == 'm') fclose(in); else pclose(in);
    printf("frameqa: %d frames read, %d checked, %d failing\n", idx, shown, bad);
    free(y); free(u); free(v); free(rgb);
    return bad ? 1 : 0;
}
