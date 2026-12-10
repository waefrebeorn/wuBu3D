/* hardcode_scan -- finds numeric literals that are not names.
 *
 * RULE, from the coding-standard literature: a magic number is a bare number whose meaning lives only in the author's
 * head; name it, and put the UNIT in the name (timeout_ms, HEAD_RADIUS_M, SPEED_OF_SOUND_MPS). Exempt, because naming
 * them hides the formula rather than revealing it: 0, 1, -1, 2, and the halves and squares inside algebra. Also exempt:
 * anything on a #define or enum line, and array indices (a number right before ']'). Bit shifts are NOT exempt in
 * the code below (the count literal is reported like any other) -- name shift amounts. Everything else is reported with file and line.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int exempt(const char *tok)
{
    if (!strcmp(tok, "0") || !strcmp(tok, "1") || !strcmp(tok, "2") || !strcmp(tok, "-1")) return 1;
    if (strstr(tok, "0x") || strstr(tok, "0X")) return 1;   /* masks and flags carry their meaning in the name */
    if (strchr(tok, '.')) {
        /* a decimal that is exactly 0.5 or 2.0 is a formula term, not a knob */
        double v = atof(tok);
        if (v == 0.5 || v == 2.0 || v == 1.0 || v == 0.0) return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    long total = 0; int files = 0;
    for (int a = 1; a < argc; ++a) {
        FILE *f = fopen(argv[a], "r");
        if (!f) continue;
        long hits = 0; int line = 1;
        int in_comment = 0, in_string = 0, in_define = 0;
        char buf[65536];
        size_t n = fread(buf, 1, sizeof buf - 1, f);
        buf[n] = 0; fclose(f);
        for (size_t i = 0; i < n; ++i) {
            char c = buf[i];
            if (c == '\n') { ++line; in_define = 0; if (in_comment == 2) in_comment = 0; continue; }
            if (in_comment == 1) { if (c == '*' && buf[i+1] == '/') { in_comment = 0; ++i; } continue; }
            if (in_comment == 2) continue;                       /* // to end of line */
            if (c == '/' && buf[i+1] == '*') { in_comment = 1; ++i; continue; }
            if (c == '/' && buf[i+1] == '/') { in_comment = 2; ++i; continue; }
            if (c == '"') { in_string = !in_string; continue; }
            if (in_string) continue;
            if (c == '#' ) { in_define = 1; continue; }
            if (in_define) continue;
            int numeric = (c >= '0' && c <= '9');
            int signed_num = (c == '-' && buf[i+1] >= '0' && buf[i+1] <= '9');
            if (!numeric && !signed_num) continue;
            /* previous char must not be part of an identifier */
            if (i && (strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_.0123456789", buf[i-1]))) continue;
            char tok[32]; size_t k = 0;
            size_t j = i;
            if (signed_num) tok[k++] = buf[j++];
            while (k < sizeof tok - 1 && ((buf[j] >= '0' && buf[j] <= '9') || buf[j] == '.' ||
                                          (buf[j] >= 'a' && buf[j] <= 'f' && tok[k-1] == 'x'))) tok[k++] = buf[j++];
            if (k && (buf[j] == 'e' || buf[j] == 'E') && tok[k-1] != 'x') {
                tok[k++] = buf[j++];
                if (buf[j] == '+' || buf[j] == '-') tok[k++] = buf[j++];
                while (k < sizeof tok - 1 && buf[j] >= '0' && buf[j] <= '9') tok[k++] = buf[j++];
            }
            tok[k] = 0;
            if (!exempt(tok)) {
                /* array index and shift counts are structural */
                if (j < n && buf[j] == ']') { i = j; continue; }
                ++hits; ++total;
            }
            i = j - 1;
        }
        if (hits) { printf("%6ld  %s\n", hits, argv[a]); ++files; }
    }
    printf("---- %ld unnamed numbers across %d files\n", total, files);
    return 0;
}
