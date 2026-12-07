#ifndef FILMC_PRIV_H
#define FILMC_PRIV_H
/* filmc_priv.h -- what the film compiler's translation units share. filmc.c was 1474 lines (the 600-line gate):
   the JSON parser, the words loader, the shot planner and the envelope reader each became a TU, and this header
   is the one place their shared types and entry points are declared -- the alternative was four copies drifting,
   which is how the ToonShot copies in the script headers happened. */
#include "filmc_types.h"
#include "../src/wu_film.h"
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#ifndef PI
#define PI 3.14159265358979323846
#endif

static inline void *xmalloc(size_t n)
{
    void *p = calloc(1, n ? n : 1);
    if (!p) { fprintf(stderr, "filmc: out of memory\n"); exit(2); }
    return p;
}

static inline char *xstrdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = xmalloc(n);
    memcpy(p, s, n);
    return p;
}

typedef enum { J_NULL, J_BOOL, J_NUM, J_STR, J_ARR, J_OBJ } JType;

typedef struct JVal {
    JType t;
    double num;
    int b;
    char *str;
    struct JVal **items;      /* array items or object values */
    char **keys;              /* object keys */
    int n;
} JVal;

JVal *j_parse_text(const char *text);
JVal *j_get(const JVal *o, const char *key);
double j_num(const JVal *o, const char *key, double dflt);
double j_arr_num(const JVal *v, int i, double dflt);
const char *j_str(const JVal *o, const char *key, const char *dflt);

double words_per_second(const char *reg);
int count_words(const char *s);
void word_push(Beat *b, const char *w, double t0, double t1);
void uppercase_into(char *dst, size_t cap, const char *src);
int load_lines_file(Film *f, const char *path);
#define FILMC_TOKW 64 /* word token buffer width (chars incl NUL): script_tokens' out rows */
int script_tokens(const char *line, char out[][FILMC_TOKW], int max);
Film *film_load(const char *path);
int load_words_file(Film *f, const char *path);
void make_shots(Film *f);
float *envelope_from_wav(const char *path, int env_n, int *got);

#endif
