#!/bin/sh
# filmc_build.sh STEM JSON OUT -- the build's one way to compile a film document into a script header.
#
# WHY THIS EXISTS. The rule used to be `bin/filmc $< $@`, with no --words and no --voice, so every build regenerated the
# header from the document alone: no word track, and an envelope of flat 0.550 stand-ins. A film whose header had been
# built by hand WITH the voice was silently rebuilt without it on the next `make`, and the only symptom was that nobody's
# mouth ever moved and the captions stopped matching the audio. The sidecar files below are the voice-derived inputs; when
# they are present the header gets the measured envelope, the word timings and the film's real length.
stem=$1; json=$2; out=$3
args=""
[ -f "vo/${stem}_words.txt" ]   && args="$args --words vo/${stem}_words.txt"
[ -f "vo/${stem}_voice.wav" ]   && args="$args --voice vo/${stem}_voice.wav"
[ -f "vo/${stem}_seconds.txt" ] && args="$args --seconds $(cat "vo/${stem}_seconds.txt")"
exec bin/filmc "$json" "$out" $args
