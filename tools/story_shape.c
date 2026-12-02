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
#define LONGEST_DEAD 4      /* five cards in a row with nothing carried over is a list */
#define MIN_CALLBACK 0.30f  /* less than a third of the words referring back is not enough to be a story */
#define TURN_RATE 0.50f     /* the turn is where half the words start referring back */
#define TURN_BY 0.85f       /* and it has to be before the last 15 percent of the film */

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

    static Word cards[MAXCARD][40];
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
        while (*p && nw[nc] < 40) {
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
    int dead = 0, longest = 0;
    float turn = -1.0f;
    float dur = t1[nc - 1] > 0 ? t1[nc - 1] : 1.0f;

    for (int i = 0; i < nc; ++i) {
        int fresh = 0;
        for (int k = 0; k < nw[i]; ++k) {
            int seen = 0;
            for (int j = i - 2; j >= 0 && !seen; --j)
                for (int m = 0; m < nw[j] && !seen; ++m)
                    if (!strcmp(cards[j][m].w, cards[i][k].w)) seen = 1;
            ++total;
            if (seen) ++repeats; else ++fresh;
        }
        if (nw[i] == 0) continue;
        if (fresh == nw[i]) { ++dead; if (dead > longest) longest = dead; } else dead = 0;
        if (turn < 0 && total > 0 && (float)repeats / (float)total >= TURN_RATE) turn = t0[i] / dur;
    }

    float cb = total ? (float)repeats / (float)total : 0.0f;
    printf("story_shape: %s -- %d cards, %ld content words, %.1f s\n", argv[1], nc, total, (double)dur);
    printf("  callback : %.2f of content words said two or more cards back\n", (double)cb);
    printf("  dead run : %d card(s) in a row introducing everything new (limit %d)\n", longest, LONGEST_DEAD);
    if (turn < 0) printf("  turn     : never -- the callback rate never passes %.0f%%\n", 100.0 * TURN_RATE);
    else printf("  turn     : at %.0f%% of the runtime (has to be before %.0f%%)\n", 100.0 * turn, 100.0 * TURN_BY);

    int bad = 0;
    if (cb < MIN_CALLBACK) { printf("  FAIL callback %.2f is under %.2f\n", (double)cb, (double)MIN_CALLBACK); bad = 1; }
    if (longest > LONGEST_DEAD) { printf("  FAIL %d cards in a row with nothing carried over\n", longest); bad = 1; }
    if (turn < 0) { printf("  FAIL the film never turns\n"); bad = 1; }
    else if (turn > TURN_BY) { printf("  FAIL the turn is at %.0f%% of the runtime, after the last beat has started\n", 100.0 * turn); bad = 1; }
    printf("story_shape: %s\n", bad ? "FAIL" : "PASS");
    return bad;
}
