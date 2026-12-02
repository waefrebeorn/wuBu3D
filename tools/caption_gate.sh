#!/bin/sh
# caption_gate -- the cards must spell the script, and a card must fit the frame.
#
# Two things went wrong with the captions and neither could be seen in a render sheet:
#   1. the sequence of cards did not reconstruct the sentence. One card per word ("AT" / "9:14 I" / "STOPPED" /
#      "WALKING" / "THE" / "STREET" / "KEPT" / "GOING") is a ticker, not a line; fixed three-word cards cut through
#      the phrase ("THE STREET KEPT" | "GOING WITHOUT ME"). The film now emits TOON_SCRIPT_TEXT -- the sentence it is
#      saying -- so the cards can be checked against it instead of against somebody's taste.
#   2. a card wider than the frame is unreadable no matter how well it is broken.
#
# checks:
#   round trip : the cards, joined and normalised, equal the script text normalised (no word dropped or doubled)
#   width      : no card over MAXCH characters (the widest card the type fits in this frame)
#   cards      : at least one card, and no card of a single letter
#   content    : every card holds at least one word that is not a function word. Breaking before a function word
#                keeps phrases whole and can leave a card with nothing in it -- "IS AN" played alone on a close-up,
#                which a viewer can neither read nor cut on.
#
# usage: sh tools/caption_gate.sh [script.h]
# exit:  0 pass, 1 fail

set -e
HDR="${1:-tools/film2_script.h}"
MAXCH="${MAXCH:-26}"
cd "$(dirname "$0")/.."
[ -f "$HDR" ] || { echo "caption_gate: no $HDR -- generate it first"; exit 2; }

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

# the script, normalised to bare words
sed -n 's/^#define TOON_SCRIPT_TEXT "\(.*\)"$/\1/p' "$HDR" \
    | tr 'A-Z' 'a-z' | tr -cs 'a-z0-9' '\n' | sed '/^$/d' > "$TMP/script.txt"

# the cards, in order, normalised the same way
awk '/TOON_CAPTION\[/{f=1;next} f&&/^};/{exit} f' "$HDR" \
    | sed -n 's/^    { "\([^"]*\)".*/\1/p' \
    | tr 'A-Z' 'a-z' | tr -cs 'a-z0-9' '\n' | sed '/^$/d' > "$TMP/cards.txt"

awk '/TOON_CAPTION\[/{f=1;next} f&&/^};/{exit} f' "$HDR" \
    | sed -n 's/^    { "\([^"]*\)".*/\1/p' > "$TMP/cardtext.txt"

ncard=$(wc -l < "$TMP/cardtext.txt" | tr -d ' ')
nword_s=$(wc -l < "$TMP/script.txt" | tr -d ' ')
nword_c=$(wc -l < "$TMP/cards.txt" | tr -d ' ')
echo "caption_gate: $HDR -- $ncard cards, $nword_s script words, $nword_c card words"

bad=0
if ! diff -q "$TMP/script.txt" "$TMP/cards.txt" >/dev/null; then
    bad=1
    echo "  FAIL the cards do not spell the script; first difference:"
    diff "$TMP/script.txt" "$TMP/cards.txt" | head -6 | sed 's/^/    /'
else
    echo "  ok   the cards, joined, are the script"
fi

long=$(awk -v m="$MAXCH" 'length($0) > m { printf "%s(%d) ", $0, length($0) }' "$TMP/cardtext.txt")
if [ -n "$long" ]; then bad=1; echo "  FAIL cards wider than $MAXCH characters: $long"; fi

if [ "$ncard" -lt 1 ]; then bad=1; echo "  FAIL no cards"; fi
if awk 'length($0) < 2 { f=1 } END{exit !f}' "$TMP/cardtext.txt"; then
    bad=1; echo "  FAIL a single-letter card"
fi

# A CARD OF FUNCTION WORDS ONLY. Same set the builder breaks on; the two have to agree or the gate tests something the
# film does not do.
fnw=$(awk '
    BEGIN { split("THE A AN IN ON OF AND BUT SO TO IT I MY THAT WITH AT ME WE YOU HE SHE WAS IS ARE BE AS BY FOR NOT NO HIS HER THEY", f, " "); for (i in f) F[f[i]] = 1 }
    {
        txt = toupper($0); gsub(/[.,;:!?]/, "", txt); n = split(txt, w, " "); c = 0
        # a token carrying a digit is not content: the builder merges a card like "AT 9:14" into its neighbour, and the
        # gate has to use the same rule or it tests something the film does not do
        for (i = 1; i <= n; ++i) if (w[i] != "" && !(w[i] in F) && w[i] !~ /[0-9]/) c++
        if (c == 0) printf "%s | ", $0
    }' "$TMP/cardtext.txt")
if [ -n "$fnw" ]; then bad=1; echo "  FAIL cards with no content word: $fnw"; fi

if [ $bad -eq 0 ]; then echo "caption_gate: PASS"; else echo "caption_gate: FAIL"; fi
exit $bad
