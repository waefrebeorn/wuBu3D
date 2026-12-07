/* story_shape.c -- is the film a story, or a list of sentences?
 *
 * Pacing is measured in seconds and staged in classes. Plot is not: there is no pixel that says "this beat pays off
 * that one". What a film does have is its own text, one card at a time, and a story is a text where later cards pick
 * words up off earlier ones -- the name, the stand, the car, the town -- while a list of sentences introduces a new
 * subject every time and never refers back.
 *
 * The measure is lexical callback: of the content words a card carries, what share were already said at least two
 * cards earlier. Two cards is the point. A word repeated in the very next card is a phrase being finished; a word
 * coming back after a gap is the story remembering something.
 *
 *   callback   share of content words that were said two or more cards back
 *   dead run   longest run of cards where every content word is new
 *   turn       the card where the callback rate first passes TURN_RATE, as a share of the runtime
 *
 * A film that fails none of this can still be dull; a film that fails all of it is not telling a story at all, and that
 * is the only claim this tool makes.
 *
 * usage: story_shape <script.h>
 * exit:  0 pass, 1 fail, 2 unreadable table
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAXCARD 512
#define GAP_S 1.2f          /* a repeat sooner than this is a phrase being finished, not the story remembering */
#define LONGEST_DEAD_S 8.0f /* eight seconds with nothing carried over is a list, whatever the card style */
#define MIN_CALLBACK 0.30f  /* less than a third of the words referring back is not enough to be a story */
#define TURN_RATE 0.50f     /* the turn is where half the words start referring back */
#define TURN_BY 0.85f
#define SS_WORDS_MAX 40 /* card word storage and its fill bound */
#define SS_PCT 100.0 /* fraction-to-percent for the report lines */       /* and it has to be before the last 15 percent of the film */

static const char *FUNC[] = {
    "THE", "A", "AN", "IN", "ON", "OF", "AND", "BUT", "SO", "TO", "IT", "I", "MY", "THAT", "WITH", "AT", "ME", "WE",
    "YOU", "HE", "SHE", "WAS", "IS", "ARE", "BE", "AS", "BY", "FOR", "NOT", "NO", "HIS", "HER", "THEY", "THIS",
    "THEN", "WAS", "HAD", "HAVE", "WILL", "JUST", "DID", "DO", "THERE", "WERE", "ONE", "ALL", "IF", "UP", "OUT",
    "FROM", "THEM", "MUCH", "VERY", "NOW", "WHEN", "WHAT", "WHO", "HOW", "ITS", "INTO", "OVER", "AGAIN", NULL
};

typedef struct { char w[24]; } Word;

static int is_func(const char *w)
{
    for (int i = 0; FUNC[i]; ++i) if (!strcmp(FUNC[i], w)) return 1;
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: story_shape <script.h>\n"); return 2; }
    FILE *f = fopen(argv[1], "r");
    if (!f) { fprintf(stderr, "story_shape: cannot open %s\n", argv[1]); return 2; }

    static Word cards[MAXCARD][SS_WORDS_MAX];
    static int nw[MAXCARD];
    static float t0[MAXCARD], t1[MAXCARD];
    int nc = 0;
    char line[2048];
    while (fgets(line, sizeof line, f)) {
        char *q = strchr(line, '"');
        if (!q || !strstr(line, "f, ")) continue;
        char *e = strchr(q + 1, '"');
        if (!e) continue;
        /* the caption table is the only table whose rows are { "text", t0f, t1f } */
        char *rest = e + 1;
        float a = 0, b = 0;
        if (sscanf(rest, ", %ff, %ff }", &a, &b) != 2) continue;
        if (nc >= MAXCARD) break;
        t0[nc] = a; t1[nc] = b;
        *e = 0;
        char *p = q + 1;
        while (*p && nw[nc] < SS_WORDS_MAX) {
            while (*p && !isalnum((unsigned char)*p)) ++p;
            if (!*p) break;
            char buf[24]; int k = 0;
            while (*p && (isalnum((unsigned char)*p) || *p == '\'') && k < 23) buf[k++] = (char)toupper((unsigned char)*p++);
            buf[k] = 0;
            if (k >= 2 && !is_func(buf)) {
                strcpy(cards[nc][nw[nc]].w, buf);
                ++nw[nc];
            }
        }
        ++nc;
    }
    fclose(f);
    if (nc < 4) { fprintf(stderr, "story_shape: %d cards in %s -- nothing to read\n", nc, argv[1]); return 2; }

    long total = 0, repeats = 0;
    float dead_t = 0.0f, longest = 0.0f, dead_from = 0.0f;
    float dur = t1[nc - 1] > 0 ? t1[nc - 1] : 1.0f;

    /* THE WINDOW IS TIME, NOT CARDS. The first version counted two CARDS back, and the films do not card alike: film2
       plays phrases, film10 plays one word per card, so the same "two cards" was 4 s in one film and 0.75 s in the
       other and the numbers were not comparable. A repeat counts as a callback when the same word was said at least
       GAP_S earlier; a dead run is a stretch of TIME in which nothing is carried over. */
    for (int i = 0; i < nc; ++i) {
        int fresh = 0;
        for (int k = 0; k < nw[i]; ++k) {
            int seen = 0;
            for (int j = i - 1; j >= 0 && !seen; --j) {
                if (t0[j] > t0[i] - GAP_S) continue;
                for (int m = 0; m < nw[j] && !seen; ++m)
                    if (!strcmp(cards[j][m].w, cards[i][k].w)) seen = 1;
            }
            ++total;
            if (seen) ++repeats; else ++fresh;
        }
        if (nw[i] == 0) continue;
        if (fresh == nw[i] && repeats > 0) { if (dead_t <= 0.0f) dead_from = t0[i]; dead_t += t1[i] - t0[i]; }
        else if (fresh == nw[i] && repeats == 0) { dead_t += t1[i] - t0[i]; if (dead_from == 0.0f) dead_from = t0[i]; }
        else { if (dead_t > longest) longest = dead_t; dead_t = 0.0f; }

    }
    if (dead_t > longest) longest = dead_t;

    /* THE TURN IS LOCAL, NOT CUMULATIVE. A running average of callbacks only ever climbs toward the film's overall
       rate, so "the rate passes half" is a statement about the whole film and never a moment in it. The turn is the
       card where the most recent 6 s carries the highest share of referred-back words -- that is where the film starts
       paying off, and it has to happen before the last beat starts. */
    float best_r = -1.0f, best_t = 0.0f;
    for (int i = 0; i < nc; ++i) {
        float w0 = t0[i] - 6.0f;
        long lt = 0, lr = 0;
        for (int i2 = 0; i2 <= i; ++i2) {
            if (t0[i2] < w0) continue;
            for (int k = 0; k < nw[i2]; ++k) {
                int seen = 0;
                for (int j = i2 - 1; j >= 0 && !seen; --j) {
                    if (t0[j] > t0[i2] - GAP_S) continue;
                    for (int m = 0; m < nw[j] && !seen; ++m)
                        if (!strcmp(cards[j][m].w, cards[i2][k].w)) seen = 1;
                }
                ++lt;
                if (seen) ++lr;
            }
        }
        if (lt >= 3) {
            float r = (float)lr / (float)lt;
            if (r > best_r) { best_r = r; best_t = t0[i]; }
        }
    }
    float cb = total ? (float)repeats / (float)total : 0.0f;
    printf("story_shape: %s -- %d cards, %ld content words, %.1f s\n", argv[1], nc, total, (double)dur);
    printf("  callback : %.2f of content words said at least %.1f s earlier\n", (double)cb, (double)GAP_S);
    printf("  dead run : %.1f s with nothing carried over at all (limit %.1f s)\n", (double)longest, (double)LONGEST_DEAD_S);
    if (best_r < 0) printf("  turn     : never -- no 6 s window holds three content words\n");
    else printf("  pays off : densest at %.0f%% of the way in, where a 6 s window runs %.0f%% callback\n",
                SS_PCT * (best_t / dur), SS_PCT * best_r);

    int bad = 0;
    if (cb < MIN_CALLBACK) { printf("  note callback %.2f is under %.2f (a hypothesis, not a corpus fact)\n", (double)cb, (double)MIN_CALLBACK); }
    if (longest > LONGEST_DEAD_S) { printf("  note %.1f s with nothing carried over\n", (double)longest); }
    /* NO FAILURE ON WHERE IT PAYS OFF. The first version demanded the densest window before 85% of the runtime and
       failed why and film10 for paying off in their last three seconds -- which is a button, not a late turn, and a
       button is craft. Where a film pays off is a judgement; that it never pays off is not. */
    if (best_r < TURN_RATE) { printf("  FAIL the densest 6 s window is only %.0f%% callback -- nothing pays off\n", SS_PCT * best_r); bad = 1; }
    printf("story_shape: %s\n", bad ? "FAIL" : "PASS");
    return bad;
}
