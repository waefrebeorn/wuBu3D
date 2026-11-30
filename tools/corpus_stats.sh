#!/bin/sh
# corpus_stats.sh — every derived number in REFERENCE_CORPUS.md, computed from docs/REF_INTAKE.json.
#
# Why this exists: the corpus had two sources of truth. A hand-maintained table claimed 18 films; the JSON held 15;
# they disagreed (1.411 vs 1.444 s mean shot) and a non-story row (a Sega Saturn engine clip with cuts:0) was
# dragging the mean cut rate to 1.848. Hand-copied statistics drift silently. This regenerates them, and a row with
# no cuts is excluded from cut-rate statistics because a tech demo is not a film.
#
# awk rather than python: this box has one usable core and the job is fifteen rows of arithmetic plus a sort.
set -e
JSON=${1:-docs/REF_INTAKE.json}
[ -f "$JSON" ] || { echo "no $JSON" >&2; exit 1; }

field() { grep -o "\"$1\": *[0-9.]*" "$JSON" | awk -F': *' '{print $2}'; }

tmp=$(mktemp)
paste -d' ' "$(field duration > /tmp/.cs_d; echo /tmp/.cs_d)" \
             "$(field cuts > /tmp/.cs_c; echo /tmp/.cs_c)" \
             "$(field mean_s > /tmp/.cs_m; echo /tmp/.cs_m)" \
             "$(field luma > /tmp/.cs_l; echo /tmp/.cs_l)" \
             "$(field saturation > /tmp/.cs_s; echo /tmp/.cs_s)" > "$tmp"

awk '
function sort(a, n,   i, j, t) { for (i = 1; i <= n; i++) for (j = i + 1; j <= n; j++) if (a[i] > a[j]) { t = a[i]; a[i] = a[j]; a[j] = t } }
function median(a, n) { sort(a, n); return (n % 2) ? a[(n + 1) / 2] : (a[n / 2] + a[n / 2 + 1]) / 2 }
{ rows++; dur = $1 + 0; cuts = $2 + 0; m = $3 + 0; lu = $4 + 0; sa = $5 + 0
  if (cuts <= 0) { skipped++; next }
  n++; D[n] = dur; M[n] = m; L[n] = lu; S[n] = sa
  sd += dur; sm += m; sl += lu; ss += sa
  if (n == 1 || m < mn) mn = m;  if (n == 1 || m > mx) mx = m
  if (n == 1 || dur < dn) dn = dur; if (n == 1 || dur > dx) dx = dur
  if (n == 1 || lu < ln) ln = lu;  if (n == 1 || lu > lx) lx = lu
  if (n == 1 || sa < sn) sn = sa;  if (n == 1 || sa > sx) sx = sa }
END {
  printf "rows in json      : %d (%d excluded: no cuts)\n", rows, skipped
  printf "story films       : %d\n", n
  printf "mean shot         : %.3f s   min %.2f  max %.2f  median %.2f\n", sm / n, mn, mx, median(M, n)
  printf "duration          : mean %.1f s   min %.2f  max %.1f  median %.1f\n", sd / n, dn, dx, median(D, n)
  printf "luma              : mean %.1f      min %.1f   max %.1f\n", sl / n, ln, lx
  printf "saturation        : mean %.3f    min %.3f   max %.3f\n", ss / n, sn, sx
}' "$tmp"
rm -f "$tmp" /tmp/.cs_d /tmp/.cs_c /tmp/.cs_m /tmp/.cs_l /tmp/.cs_s
