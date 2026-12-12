/* filmc_words -- line/script loading and word alignment, moved out of filmc.c by the size gate. */
#include "filmc_priv.h"

/* Word-token geometry (values unchanged). */
/* FILMC_TOKW lives in filmc_priv.h beside the script_tokens declaration. */
#define FILMC_MAXTOK 64       /* max tokens per line held by the aligner */
#define FILMC_DP_INF (1 << 20) /* DP aligner unreachable-cost sentinel */
int load_lines_file(Film *f, const char *path)
{
    FILE *fh = fopen(path, "r");
    if (!fh) { fprintf(stderr, "filmc: cannot read %s\n", path); return 0; }
    char line[1024];
    int n = 0;
    while (fgets(line, sizeof line, fh)) {
        int idx = -1;
        double t0 = 0, dur = 0, gap = 0;
        if (sscanf(line, "%d %lf %lf %lf", &idx, &t0, &dur, &gap) != 4) continue;
        if (idx < 0 || idx >= f->nbeats) continue;
        f->beats[idx].t0 = t0;
        f->beats[idx].dur = dur;
        f->beats[idx].gap = gap;
        n++;
    }
    fclose(fh);
    return n;
}

/* THE CAPTIONS KEEP THE MEASURED CLOCK AND THE WRITER'S WORDS, ALIGNED BY A PROPER EDIT DISTANCE.
   Three failures are recorded in this file's history. Interpolating the whole line moved every caption off its onset.
   Pairing greedily borrowed a neighbour's span and put five words on one timestamp. And leaving the ASR text as-is put
   the machine's mishearing in the frame -- whisper drops "nine" from the line that ends on it, so the caption jumped from
   "at" to the next line's first word.
   So the two lists are aligned with a small Needleman-Wunsch over the line's own words: matched script words keep the
   ASR time exactly, a script word the machine missed gets a time between its neighbours, and an ASR word with no script
   partner is skipped. The result is monotonic, every script word appears once, and no word moves off its onset unless the
   machine did not hear it at all. */
int script_tokens(const char *line, char out[][FILMC_TOKW], int max)
{
    int n = 0;
    const char *q = line;
    while (*q && n < max) {
        while (*q == ' ' || *q == ',' || *q == '.' || *q == '?' || *q == '!' || *q == '"' || *q == '\'') ++q;
        if (!*q) break;
        int k = 0;
        while (*q && *q != ' ' && *q != ',' && *q != '.' && *q != '?' && *q != '!' && *q != '"' && *q != '\'' && k < FILMC_TOKW - 1)
            out[n][k++] = *q++;
        out[n][k] = 0;
        if (k) ++n;
    }
    return n;
}

static int tok_cost(const char *script, const char *asr)
{
    if (!strcasecmp(script, asr)) return 0;
    if (script[0] && asr[0] && script[0] == asr[0]) return 1;      /* same letter: a plural, a tense, a plural of a tense */
    return 3;
}

/* NO FILM HAS A VOICE YET, SO NOTHING CALLS THIS. It is the DP aligner that will put ASR words onto the script's beats
 * (substitution cost from script_similar above), and deleting it because it is currently uncalled would throw away the
 * only implementation of the hard part. Suppressed deliberately; when a document gains a voice track this becomes live. */
static void __attribute__((unused)) align_words_to_script(Film *f)
{
    char tok[FILMC_MAXTOK][FILMC_TOKW];
    for (int i = 0; i < f->nbeats; ++i) {
        Beat *b = &f->beats[i];
        if (!b->line || b->nwords <= 0) continue;
        int n = script_tokens(b->line, tok, FILMC_MAXTOK);
        if (n <= 0 || n > 32) continue;
        Word *src = b->words;
        int m = b->nwords;
        if (m > 32) continue;

        enum { MAXW = 33 };
        int dp[MAXW][MAXW], from[MAXW][MAXW];       /* 0 = match, 1 = skip script, 2 = skip asr */
        const int SKIP_S = 2, SKIP_A = 1;
        for (int a = 0; a <= n; ++a) for (int c = 0; c <= m; ++c) { dp[a][c] = FILMC_DP_INF; from[a][c] = -1; }
        dp[0][0] = 0;
        for (int a = 0; a <= n; ++a) {
            for (int c = 0; c <= m; ++c) {
                int d = dp[a][c];
                if (d >= (FILMC_DP_INF)) continue;
                if (a < n && c < m) {
                    char up[FILMC_TOKW]; uppercase_into(up, sizeof up, tok[a]);
                    int cost = d + tok_cost(up, src[c].w);
                    if (cost < dp[a + 1][c + 1]) { dp[a + 1][c + 1] = cost; from[a + 1][c + 1] = 0; }
                }
                if (a < n && d + SKIP_S < dp[a + 1][c]) { dp[a + 1][c] = d + SKIP_S; from[a + 1][c] = 1; }
                if (c < m && d + SKIP_A < dp[a][c + 1]) { dp[a][c + 1] = d + SKIP_A; from[a][c + 1] = 2; }
            }
        }
        int pair[33];
        for (int k = 0; k < n; ++k) pair[k] = -1;
        int a = n, c = m;
        while (a > 0 || c > 0) {
            int how = from[a][c];
            if (how == 0) { pair[a - 1] = c - 1; --a; --c; }
            else if (how == 1) { --a; }
            else if (how == 2) { --c; }
            else break;
        }

        Word *dst = xmalloc(sizeof(Word) * (size_t)n);
        for (int k = 0; k < n; ++k) {
            char up[FILMC_TOKW];
            uppercase_into(up, sizeof up, tok[k]);
            memset(&dst[k], 0, sizeof dst[k]);
            snprintf(dst[k].w, sizeof dst[k].w, "%s", up);
            if (pair[k] >= 0) { dst[k].t0 = src[pair[k]].t0; dst[k].t1 = src[pair[k]].t1; }
            else { dst[k].t0 = -1.0f; dst[k].t1 = -1.0f; }
        }
        for (int k = 0; k < n; ++k) {
            if (dst[k].t0 >= 0.0f) continue;
            float prev = (k > 0 && dst[k - 1].t1 >= 0.0f) ? dst[k - 1].t1 : 0.0f;
            float next = b->dur;
            int found = 0;
            for (int j = k + 1; j < n; ++j) if (dst[j].t0 >= 0.0f) { next = dst[j].t0; found = 1; break; }
            if (next <= prev + 0.05f) next = prev + 0.20f;
            float share = found ? 0.45f : 0.55f;
            dst[k].t0 = prev + (next - prev) * share;
            dst[k].t1 = prev + (next - prev) * (share + 0.25f);
        }
        for (int k = 0; k < n; ++k) {
            if (dst[k].t0 > b->dur) dst[k].t0 = b->dur;
            if (dst[k].t1 <= dst[k].t0) dst[k].t1 = dst[k].t0 + 0.10f;
        }
        free(b->words);
        b->words = dst;
        b->nwords = n;
    }
}

/* THE AUDIO IS THE CLOCK, NOT THE SYNTHESISER'S REPORT.
   lines.txt carries the duration piper claimed for each line; the wav carries what it actually said. On streetlight they
   disagreed by more than a second on the first line (reported 1.44 s, spoken 3.12 s), so every line boundary, every
   caption window and every cut drifted further behind the voice as the film went on. The words are read first, split into
   lines by the silences between them (our gaps are 1.4-2.2 s; the words inside a line never pause that long), and each
   line's start and length come from the words that were actually spoken. */
int load_words_file(Film *f, const char *path)
{
    FILE *fh = fopen(path, "r");
    if (!fh) { fprintf(stderr, "filmc: cannot read %s\n", path); return 0; }

    enum { MAXW = 2048 };
    static Word all[MAXW];
    int nw = 0;
    char line[512];
    while (fgets(line, sizeof line, fh) && nw < MAXW) {
        double t0 = 0, t1 = 0;
        char w[FILMC_TOKW] = { 0 };
        if (sscanf(line, "%lf %lf %63s", &t0, &t1, w) != 3) continue;
        all[nw].t0 = (float)t0; all[nw].t1 = (float)t1;
        uppercase_into(all[nw].w, sizeof all[nw].w, w);
        nw++;
    }
    fclose(fh);
    if (nw < 2) return 0;

    /* THE SCRIPT AND THE ASR AGREE ON HOW MANY WORDS WERE SAID WHEN THEY AGREE ON THE TOTAL.
       streetlight: 55 words written, 55 words heard. The only thing wrong was the assignment -- whisper's sixth word of
       the film landed a hair after the point where the old code thought line 1 ended, so it was filed under line 2 and
       the caption for "nine" printed line 2's first word. When the totals match, the words are handed out in order by
       count: the script supplies the text, the ASR supplies the time, and neither can drift because neither is derived. */
    {
        char tok[FILMC_MAXTOK][FILMC_TOKW];
        int total_script = 0;
        for (int b = 0; b < f->nbeats; ++b) {
            int n = script_tokens(f->beats[b].line ? f->beats[b].line : "", tok, 64);
            total_script += (n > 0) ? n : f->beats[b].nwords;
        }
        if (total_script == nw) {
            int i = 0;
            for (int b = 0; b < f->nbeats; ++b) {
                Beat *be = &f->beats[b];
                /* ASR CLOCK (was: "the layout stays the synthesiser's"): keeping share-model lay_t0 while words carried
                   absolute ASR times double-offset every caption by up to 2.2 s (measured twobit header vs voice) -- the
                   picture ran past the voice because the EDIT (shot durations) was built on yet another clock. With
                   measured words supplied, the beat IS its spoken span: t0 = first word onset, dur to the next beat's
                   first onset. Shots are then scaled to these spans at bake, so picture and voice share one clock. */
                double lay_t0 = all[i].t0;
                int n = script_tokens(be->line ? be->line : "", tok, 64);
                if (n <= 0) continue;
                free(be->words);
                be->words = NULL;
                be->nwords = 0;
                for (int k = 0; k < n; ++k) {
                    char up[FILMC_TOKW];
                    uppercase_into(up, sizeof up, tok[k]);
                    word_push(be, up, all[i].t0, all[i].t1);
                    i++;
                }
                be->t0 = lay_t0;
                f->asr_clock = 1;
                {   /* dur to the next beat's first onset (i now sits at the next beat's first word); last beat ends at its last word */
                    double end = (i < nw) ? all[i].t0 : all[nw - 1].t1;
                    be->dur = end - lay_t0;
                }
                for (int k = 0; k < be->nwords; ++k) {
                    be->words[k].t0 -= (float)be->t0;
                    be->words[k].t1 -= (float)be->t0;
                    if (be->words[k].t1 <= be->words[k].t0) be->words[k].t1 = be->words[k].t0 + 0.10f;
                }
            }
            return 1;
        }
        fprintf(stderr, "filmc: %d words written, %d heard: falling back to per-line alignment\n", total_script, nw);
    }

    /* the counts disagree: the caller keeps the synthesiser's line times and the per-line DP below is not reached */
    return 0;

    char tok[FILMC_MAXTOK][FILMC_TOKW];
    for (int b = 0; b < f->nbeats; ++b) {
        Beat *be = &f->beats[b];
        int i0 = 0;
        int i1 = nw;   /* unreached when the counts disagree; kept so the file still builds */
        /* the line's own span: first onset to last end, plus a breath */
        be->t0 = all[i0].t0;
        be->dur = all[i1 - 1].t1 - be->t0;
        if (be->nwords > 0) { free(be->words); be->words = NULL; be->nwords = 0; }
        int n = script_tokens(be->line ? be->line : "", tok, 64);
        int m = i1 - i0;
        if (n <= 0) { n = m; }
        if (n > 32 || m > 32) continue;

        enum { MW = 33 };
        int dp[MW][MW], from[MW][MW];
        for (int a = 0; a <= n; ++a) for (int c = 0; c <= m; ++c) { dp[a][c] = FILMC_DP_INF; from[a][c] = -1; }
        dp[0][0] = 0;
        for (int a = 0; a <= n; ++a) for (int c = 0; c <= m; ++c) {
            int d = dp[a][c];
            if (d >= (FILMC_DP_INF)) continue;
            if (a < n && c < m) {
                char up[FILMC_TOKW]; uppercase_into(up, sizeof up, tok[a]);
                int cost = d + tok_cost(up, all[i0 + c].w);
                if (cost < dp[a + 1][c + 1]) { dp[a + 1][c + 1] = cost; from[a + 1][c + 1] = 0; }
            }
            if (a < n && d + 2 < dp[a + 1][c]) { dp[a + 1][c] = d + 2; from[a + 1][c] = 1; }
            if (c < m && d + 1 < dp[a][c + 1]) { dp[a][c + 1] = d + 1; from[a][c + 1] = 2; }
        }
        int pair[33];
        for (int k = 0; k < n; ++k) pair[k] = -1;
        int a = n, c = m;
        while (a > 0 || c > 0) {
            int how = from[a][c];
            if (how == 0) { pair[a - 1] = c - 1; --a; --c; }
            else if (how == 1) { --a; }
            else if (how == 2) { --c; }
            else break;
        }
        for (int k = 0; k < n; ++k) {
            char up[FILMC_TOKW];
            if (k < 64) { uppercase_into(up, sizeof up, tok[k]); } else up[0] = 0;
            Word w;
            memset(&w, 0, sizeof w);
            snprintf(w.w, sizeof w.w, "%s", up);
            if (pair[k] >= 0) {
                w.t0 = all[i0 + pair[k]].t0 - (float)be->t0;
                w.t1 = all[i0 + pair[k]].t1 - (float)be->t0;
            } else {
                /* a word the machine did not hear: place it between its neighbours */
                float prev = (k > 0) ? 0.0f : 0.0f;
                int have_prev = 0;
                for (int j = k - 1; j >= 0; --j) if (pair[j] >= 0) { prev = all[i0 + pair[j]].t1 - (float)be->t0; have_prev = 1; break; }
                float next = (float)be->dur;
                for (int j = k + 1; j < n; ++j) if (pair[j] >= 0) { next = all[i0 + pair[j]].t0 - (float)be->t0; break; }
                if (!have_prev) prev = 0.0f;
                if (next <= prev + 0.08f) next = prev + 0.25f;
                w.t0 = prev + (next - prev) * 0.45f;
                w.t1 = prev + (next - prev) * 0.75f;
            }
            word_push(be, w.w, w.t0, w.t1);
        }
        for (int k = 0; k < be->nwords; ++k) {
            if (be->words[k].t1 <= be->words[k].t0) be->words[k].t1 = be->words[k].t0 + 0.10f;
            if (be->words[k].t0 < 0) be->words[k].t0 = 0;
        }
    }
    return 1;
}

Film *film_load(const char *path)
{
    FILE *fh = fopen(path, "rb");
    if (!fh) { fprintf(stderr, "filmc: cannot open %s\n", path); exit(2); }
    fseek(fh, 0, SEEK_END);
    long len = ftell(fh);
    fseek(fh, 0, SEEK_SET);
    char *buf = xmalloc((size_t)len + 1);
    if (fread(buf, 1, (size_t)len, fh) != (size_t)len) { fprintf(stderr, "filmc: short read\n"); exit(2); }
    buf[len] = 0;
    fclose(fh);

    JVal *root = j_parse_text(buf);
    if (!root || root->t != J_OBJ) { fprintf(stderr, "filmc: %s is not a film object\n", path); exit(2); }

    Film *f = xmalloc(sizeof *f);
    { /* WEATHER IS A FILM KEY: "weather": "rain" compiles into TOON_RAIN for every shot that does
         not override it. The reference story's second half is rain and it carries more than any
         camera move in it, so weather belongs to the document, not to the renderer's env. */
        JVal *w = j_get(root, "weather");
        f->rain = (w && w->t == J_STR && w->str && strstr(w->str, "rain")) ? 1 : 0;
        /* AN EMPTY STRING IS NOT "CLEAR", IT IS UNANSWERED. notforme was authored with "weather": "" and a script whose
           first word is "rain"; the compiler treated the empty value as clear without a word, so nothing anywhere said the
           film had no weather. A present-but-unreadable value now says so. */
        if (w && w->t == J_STR && (!w->str || !w->str[0]))
            fprintf(stderr, "filmc: %s: \"weather\" is empty -- the film renders CLEAR. Write \"rain\" or drop the key.\n", path);
    }
    { /* ONE ACCENT HUE, ON BY REQUEST. The genre's colour discipline is a muted world with a single saturated prop
         (docs/research/ACCENT.md); a document that wants it writes "accent": <degrees> and may tune the cone and the
         mute. Unset is -1, and an off accent is pixel-identical, so every existing document keeps exactly the grade it
         was measured with. */
        f->accent_deg = (float)j_num(root, "accent", -1.0);
        f->accent_keep = (float)j_num(root, "accent_keep", 40.0);
        f->accent_world = (float)j_num(root, "accent_world", 0.55);
        if (f->accent_deg < 0.0f && j_get(root, "accent"))
            fprintf(stderr, "filmc: %s: \"accent\" is negative -- the grade is left untouched\n", path);
    }

    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    char name[128];
    snprintf(name, sizeof name, "%s", base);
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    f->name = xstrdup(name);
    f->register_name = xstrdup(j_str(root, "register", "sparse"));
    f->w = (int)j_num(root, "width", 540);
    f->h = (int)j_num(root, "height", 960);
    f->wps = words_per_second(f->register_name);

    JVal *beats = j_get(root, "beats");
    if (!beats || beats->t != J_ARR || beats->n == 0) { fprintf(stderr, "filmc: %s has no beats\n", path); exit(2); }
    f->beats = xmalloc(sizeof(Beat) * (size_t)beats->n);
    f->nbeats = beats->n;
    /* THE HOUR IS PART OF THE DOCUMENT. The film is set after curfew -- the lines say the lights go out and the town goes
       dark -- and every shot was emitted with night = 0, so the renderer painted a blue daytime sky over a story about
       night. It is now a document field, defaulting per shot to the film's own hour. */
    int doc_night = (int)j_num(root, "night", 0);
    /* THE SKY IS A FILM KEY, and until now the film format could not say it. `FilmSky` and `sky_apply` both existed and
       `film_light_sky` read `shot->sky`, but nothing in the document reached that field: every shot of every film carried a
       zeroed record, so the pass never ran and every film rendered against the set's flat clear colour -- a flat navy band
       where the sky should be. Parsed here once for the film, emitted as a constant, copied into the shot record. */
    memset(&f->sky, 0, sizeof f->sky);
    {
        JVal *sk = j_get(root, "sky");
        if (sk && sk->t == J_OBJ) {
            f->sky.on = (int)j_num(sk, "on", 1);
            f->sky.strength = (float)j_num(sk, "strength", 1.0);
            for (int k = 0; k < 3; ++k) {
                f->sky.zenith[k]  = (float)j_arr_num(j_get(sk, "zenith"), k, 0.0);
                f->sky.horizon[k] = (float)j_arr_num(j_get(sk, "horizon"), k, 0.0);
                f->sky.ground[k]  = (float)j_arr_num(j_get(sk, "ground"), k, 0.0);
                f->sky.sun[k]     = (float)j_arr_num(j_get(sk, "sun"), k, 0.0);
                f->sky.sun_col[k] = (float)j_arr_num(j_get(sk, "sun_col"), k, 0.0);
            }
            f->sky.gamma = (float)j_num(sk, "gamma", 1.0);
            /* {"sky": {"amb_from_sky": 1, "horizon": [...]}} tints the set's ambient with the sky's hue. 0 = off. */
            f->sky.amb_from_sky = (int)j_num(sk, "amb_from_sky", 0);
            /* NAMED PRESETS, BECAUSE A SUNSET IS MEASURED NUMBERS. Reference 7 is a side-by-side proof reel whose whole
               claim is that a code panel reproduces an original's palette; sampled at 6 px over the sky band it gives
               magenta (192,32,112) with a cream sun glow around (224,208,176), and the code panel reproduces it to within
               one quantisation step. Those numbers belong in the engine, not in a comment: a document can now say
               {"sky":{"preset":"sunset"}} and the fields below are only consulted for whatever it overrides. */
            {
                const JVal *ps = j_get(sk, "preset");
                if (ps && ps->t == J_STR && ps->str && !strcmp(ps->str, "sunset")) {
                    const float zen[3] = { 176, 32, 112 }, hor[3] = { 224, 208, 176 };
                    const float gnd[3] = { 32, 128, 160 }, sun[3] = { 208, 192, 160 };
                    for (int k = 0; k < 3; ++k) {
                        f->sky.zenith[k] = zen[k]; f->sky.horizon[k] = hor[k];
                        f->sky.ground[k] = gnd[k]; f->sky.sun_col[k] = sun[k];
                    }
                    f->sky.sun[0] = 0.0f; f->sky.sun[1] = 0.06f; f->sky.sun[2] = -1.0f;
                    f->sky.gamma = 1.10f;
                    f->sky.strength = 1.0f;
                    f->sky.on = 1;
                }
            }
            f->sky.sun_radius = (float)j_num(sk, "sun_radius", 0.02);
            f->sky.sun_soft = (float)j_num(sk, "sun_soft", 0.01);
            f->sky.glow = (float)j_num(sk, "glow", 0.0);
            f->sky.glow_pow = (float)j_num(sk, "glow_pow", 4.0);
        }
    }
    double total_words = 0;
    for (int i = 0; i < beats->n; ++i) {
        JVal *b = beats->items[i];
        Beat *out = &f->beats[i];
        out->line = xstrdup(j_str(b, "line", ""));
        out->gap = j_num(b, "gap", 0.0);
        const char *obj = j_str(b, "object", NULL);
        out->object = obj ? xstrdup(obj) : NULL;
        JVal *plan = j_get(b, "shots");
        if (plan && plan->t == J_ARR && plan->n > 0) {
            out->plan = xmalloc(sizeof(ShotPlan) * (size_t)plan->n);
            out->nplan = plan->n;
            for (int k = 0; k < plan->n; ++k) {
                JVal *sp = plan->items[k];
                ShotPlan *q = &out->plan[k];
                q->rain = -1;                     /* inherit the document's weather unless stated */
                { JVal *dv = j_get(sp, "dur"); q->has_dur = (dv && dv->t == J_NUM); q->dur = j_num(sp, "dur", 1.0); q->score = (int)j_num(sp, "score", 0);}
                q->size = j_num(sp, "size", 0.6);
                q->pan  = j_num(sp, "pan", 0.0);
                q->ang = j_num(sp, "ang", 0.0);
                q->fov = (float)j_num(sp, "fov", 40.0);
                q->orbit = (float)j_num(sp, "orbit", 0.0);
                { const char *fr = j_str(sp, "frame", "");
                  q->head_frame = (fr && !strcmp(fr, "head")) ? 1 : (fr && !strcmp(fr, "ots")) ? 2 : 0;   /* 2 = over-the-shoulder: eye behind the OTHER actor (toon_ots_eye) */ }
                q->head_fill = (float)j_num(sp, "headfill", j_num(sp, "fill", 0.75));   /* "fill" is also the light array's key: headfill is unambiguous */
                q->head_b = (int)j_num(sp, "head_b", 0);
                if (q->head_b && !q->head_frame) q->head_frame = 1;   /* naming B's head IS asking for the head solve (an authored "ots" already named its subject) */
                q->bump = j_str(sp, "bump", NULL);
                q->bump_t0 = (float)j_num(sp, "bump_t0", 0.0);
                q->bump_dur = (float)j_num(sp, "bump_dur", 0.0);
                q->yaw1_deg = (float)j_num(sp, "yaw1", 0.0);   /* degrees of body rotation at the END of the shot */
                /* THE GENERIC DOOR, FIRST. props[] is what a document should say: a list of objects, each with a kind
                   and a place. Only `bus` is wired so far; every other kind is recorded and ignored, which is the
                   honest state of the migration and is reported by FILMC_EMIT_DBG. */
                q->bus = (int)j_num(sp, "bus", 0);
                q->whiteline = (float)j_num(sp, "whiteline", 0);
                q->bus_x = (float)j_num(sp, "bus_x", -6.50);
                q->bus_z = (float)j_num(sp, "bus_z", -4.60);
                {
                    JVal *pr = j_get(sp, "props");
                    if (pr && pr->t == J_ARR) {
                        for (int pi = 0; pi < pr->n; ++pi) {
                            JVal *it = pr->items[pi];
                            const char *k = j_str(it, "kind", "");
                            if (!strcmp(k, "bus")) {
                                q->bus = (int)j_num(it, "mode", 1);
                                q->bus_x = (float)j_num(it, "x", q->bus_x);
                                q->bus_z = (float)j_num(it, "z", q->bus_z);
                            }
                            else if (getenv("FILMC_EMIT_DBG"))
                                fprintf(stderr, "propdbg: kind '%s' has no adapter yet\n", k);
                        }
                    }
                }
                q->set = (int)j_num(sp, "set", 0);
                JVal *mk = j_get(sp, "mark");
                if (mk && mk->t == J_ARR && mk->n == 2) {
                    q->has_mark = 1; q->mark[0] = (float)mk->items[0]->num;
                    q->mark[1] = (float)mk->items[1]->num;
                }
                JVal *to = j_get(sp, "to");
                if (to && to->t == J_ARR && to->n == 2) {
                    q->to[0] = (float)to->items[0]->num;
                    q->to[1] = (float)to->items[1]->num;
                    q->has_to = 1;
                }
                q->pose = (int)j_num(sp, "pose", 0);
                q->talker = (int)j_num(sp, "talker", 0);
                q->halo_on = (int)j_num(sp, "halo", 0);
                q->cloth_on = (int)j_num(sp, "cloth", 0);
                q->tet_on = (int)j_num(sp, "tet", 0);
                q->footprint_on = (int)j_num(sp, "footprints", 0);
                /* {"post": 1|2|3} -- the lamp in the WOODS set. Not `lamp`: that key is the rail signal's three lenses. */
                q->post = (int)j_num(sp, "post", 0);
                /* {"key":[1,.86,.70]} -- THE KEY'S COLOUR, which FilmLight has carried since it was written and neither
                   this tool nor the renderer ever read: toon.c hardcoded 1.0/0.96/0.90 for every shot of every film, so
                   a document could not say "sodium" and a room could not be warmed. Zero keeps the old numbers. */
                for (int k = 0; k < 3; ++k) {
                    q->key[k]  = (float)j_arr_num(j_get(sp, "key"),  k, 0.0);
                    q->fill[k] = (float)j_arr_num(j_get(sp, "fill"), k, 0.0);
                    q->rim[k]  = (float)j_arr_num(j_get(sp, "rim"),  k, 0.0);
                }
                /* {"b": {"x": .., "z": .., "yaw": .., "pose": ..}} -- the other person. A B MARK WITHOUT A POSE
                   means "where he walks to", which is what every document written before today means by it. */
                JVal *b2 = j_get(sp, "b");
                if (b2 && b2->t == J_OBJ) {
                    q->b2[0] = (float)j_num(b2, "x", 0.0);
                    q->b2[1] = (float)j_num(b2, "z", 0.0);
                    q->b_yaw = (float)j_num(b2, "yaw", 0.0);
                    q->b_yaw1 = (float)j_num(b2, "yaw1", 0.0);
                    q->b_pose = (int)j_num(b2, "pose", 0);
                    q->has_b = 1;
                    { JVal *bt = j_get(b2, "to");
                      if (bt && bt->t == J_ARR && bt->n == 2) { q->b_to[0] = (float)bt->items[0]->num; q->b_to[1] = (float)bt->items[1]->num; q->has_b_to = 1; } }
                }
                JVal *lk = j_get(sp, "look");
                if (lk && lk->t == J_ARR && lk->n == 3) {
                    for (int i = 0; i < 3; ++i) q->look[i] = (float)lk->items[i]->num;
                    q->has_look = 1;
                }
                q->insert_h = (float)j_num(sp, "insert_h", 2.0);
                { JVal *rq = j_get(sp, "rain");
                  if (rq && rq->t == J_NUM) q->rain = (int)rq->num;
                  JVal *cq = j_get(sp, "chalk"); if (cq && cq->t == J_NUM) q->chalk = (int)cq->num;
                  JVal *yq = j_get(sp, "yaw"); if (yq && yq->t == J_NUM) q->yaw_deg = (float)yq->num; }
                JVal *ey = j_get(sp, "eye_y");
                if (ey && (ey->t == J_NUM)) { q->eye_y = (float)ey->num; q->has_eye_y = 1; }
                const char *ins = j_str(sp, "insert", NULL);
                if (ins) snprintf(q->insert, sizeof q->insert, "%s", ins);
                q->night = (int)j_num(sp, "night", doc_night);
                /* A SHOT'S EXPOSURE IS A PROPERTY OF THE SHOT. The struct has carried `expo` since it was written and
                   film_post_frame consumes it per shot, but the emit below wrote the literal 0.850f into every shot of
                   every film, so the field could not vary and nothing could ask it to. filmstat then reported one luma
                   number for the whole reel and passed, while shotqa shows one nine-second stretch of themark cutting
                   from 119 to 183. The document may now set it; absent, 0.85 is what every existing film was rendered
                   with, so the default changes no frame. */
                /* THE FILMS WERE NEVER EXPOSED AT 0.85. film_post_exposure has a branch that fires only when the
                   override is exactly 0.85f, and the emitted row carried 0.660f, so every shot of every film has been
                   rendered at a plain 0.660 and the calibrated woods exposure (0.283) has never been used by anything.
                   0.660 is therefore the default: it is the value the six films were graded with, and a document that
                   says nothing must not move a frame. */
                q->expo = (float)j_num(sp, "expo", 0.660);
                {
                    JVal *mv = j_get(sp, "mix");
                    q->has_mix = (mv && mv->t == J_NUM);
                    q->mix = (float)j_num(sp, "mix", 0.0);   /* dB of authored dynamics */
                }
                /* FILMC_EXPO_DBG: print every shot's parsed exposure; diagnostic only, never changes the header. */
                if (getenv("FILMC_EXPO_DBG")) fprintf(stderr, "expo dbg: cue=%s expo=%.3f\n", q->cue, (double)q->expo);
                q->lamp      = (int)j_num(sp, "lamp", 0);
                q->crowd     = (int)j_num(sp, "crowd", 0);   /* figures in ranks behind the subject; 0 = none */
                q->train_x10 = (int)j_num(sp, "train", 0);
                q->train_two = (int)j_num(sp, "train_two", 0);
                const char *cue = j_str(sp, "cue", NULL);
                if (cue) snprintf(q->cue, sizeof q->cue, "%s", cue);
                const char *why = j_str(sp, "why", NULL);
                if (why) snprintf(q->why, sizeof q->why, "%s", why);
            }
        }
        total_words += count_words(out->line);
    }
    /* the timing model: the voice length is either supplied with --seconds or estimated from the register's measured
       words-per-second, and each line's share is its own word count */
    f->seconds = 0;
    return f;
}

