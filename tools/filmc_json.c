/* filmc_json -- the tiny JSON parser (subset the film schema uses), moved out of filmc.c by the size gate. */
#include "filmc_priv.h"

/* --------------------------------------------------------------- tiny JSON */
/* A film is a small, known document. This parser handles the JSON subset the schema uses — objects, arrays, strings,
   numbers, true/false/null — and rejects anything else, which is the point: a film that does not parse is a film the
   renderer must not be handed. */
/* JType/JVal now live in filmc_priv.h (shared by every filmc TU). */


static const char *P;   /* parse cursor */

static void j_fail(const char *msg)
{
    fprintf(stderr, "filmc: JSON error: %s near '%.24s'\n", msg, P ? P : "");
    exit(2);
}

static void j_ws(void) { while (*P && isspace((unsigned char)*P)) P++; }

static JVal *j_new(JType t) { JVal *v = xmalloc(sizeof *v); v->t = t; return v; }

static JVal *j_val(void);

static char *j_string(void)
{
    if (*P != '"') j_fail("expected a string");
    ++P;
    size_t cap = 32, n = 0;
    char *s = xmalloc(cap);
    while (*P && *P != '"') {
        char c = *P++;
        if (c == '\\') {
            char e = *P++;
            switch (e) {
            case 'n': c = '\n'; break;
            case 't': c = '\t'; break;
            case 'r': c = '\r'; break;
            case 'b': c = '\b'; break;
            case 'f': c = '\f'; break;
            case 'u': {
                unsigned cp = 0;
                for (int i = 0; i < 4; ++i) {
                    char h = *P++;
                    cp <<= 4;
                    if (h >= '0' && h <= '9') cp |= (unsigned)(h - '0');
                    else if (h >= 'a' && h <= 'f') cp |= (unsigned)(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') cp |= (unsigned)(h - 'A' + 10);
                    else j_fail("bad \\u escape");
                }
                c = (char)(cp < 128 ? cp : '?');     /* ASCII films: a non-ASCII code point becomes '?' */
                break;
            }
            default: c = e; break;
            }
        }
        if (n + 2 > cap) { cap *= 2; char *ns = xmalloc(cap); memcpy(ns, s, n); free(s); s = ns; }
        s[n++] = c;
    }
    if (*P != '"') j_fail("unterminated string");
    ++P;
    s[n] = 0;
    return s;
}

static JVal *j_val(void)
{
    j_ws();
    if (!*P) j_fail("unexpected end of input");
    if (*P == '{') {
        ++P;
        JVal *v = j_new(J_OBJ);
        j_ws();
        if (*P == '}') { ++P; return v; }
        for (;;) {
            j_ws();
            char *k = j_string();
            j_ws();
            if (*P != ':') j_fail("expected ':'");
            ++P;
            JVal *item = j_val();
            v->keys = realloc(v->keys, sizeof(char *) * (size_t)(v->n + 1));
            v->items = realloc(v->items, sizeof(JVal *) * (size_t)(v->n + 1));
            v->keys[v->n] = k;
            v->items[v->n] = item;
            v->n++;
            j_ws();
            if (*P == ',') { ++P; continue; }
            if (*P == '}') { ++P; return v; }
            j_fail("expected ',' or '}'");
        }
    }
    if (*P == '[') {
        ++P;
        JVal *v = j_new(J_ARR);
        j_ws();
        if (*P == ']') { ++P; return v; }
        for (;;) {
            JVal *item = j_val();
            v->items = realloc(v->items, sizeof(JVal *) * (size_t)(v->n + 1));
            v->items[v->n++] = item;
            j_ws();
            if (*P == ',') { ++P; continue; }
            if (*P == ']') { ++P; return v; }
            j_fail("expected ',' or ']'");
        }
    }
    if (*P == '"') { JVal *v = j_new(J_STR); v->str = j_string(); return v; }
    if (!strncmp(P, "true", sizeof "true" - 1)) { P += sizeof "true" - 1; JVal *v = j_new(J_BOOL); v->b = 1; return v; }
    if (!strncmp(P, "false", sizeof "false" - 1)) { P += sizeof "false" - 1; JVal *v = j_new(J_BOOL); v->b = 0; return v; }
    if (!strncmp(P, "null", sizeof "null" - 1)) { P += sizeof "null" - 1; return j_new(J_NULL); }
    {
        char *end = NULL;
        double d = strtod(P, &end);
        if (end == P) j_fail("expected a value");
        P = end;
        JVal *v = j_new(J_NUM);
        v->num = d;
        return v;
    }
}

JVal *j_get(const JVal *o, const char *key)
{
    if (!o || o->t != J_OBJ) return NULL;
    for (int i = 0; i < o->n; ++i)
        if (!strcmp(o->keys[i], key)) return o->items[i];
    return NULL;
}

double j_num(const JVal *o, const char *key, double dflt)
{
    JVal *v = j_get(o, key);
    return (v && v->t == J_NUM) ? v->num : dflt;
}

/* element i of an array value, which the scalar helpers cannot reach */
double j_arr_num(const JVal *v, int i, double dflt)
{
    if (!v || v->t != J_ARR || i < 0 || i >= v->n) return dflt;
    JVal *e = v->items[i];
    return (e && e->t == J_NUM) ? e->num : dflt;
}

const char *j_str(const JVal *o, const char *key, const char *dflt)
{
    JVal *v = j_get(o, key);
    return (v && v->t == J_STR) ? v->str : dflt;
}

JVal *j_parse_text(const char *text) { P = text; return j_val(); }
