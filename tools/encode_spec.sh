#!/bin/sh
# encode_spec — THE delivery encode parameters, one place (GAPS section H).
# Sourced by the delivery scripts; encode_spec_gate.sh fails if a delivery site deviates.
#
# Spec (from @Jimosax 2129794309516075152 X-daily targets, adapted to this lane's measured
# audio target):
#   video  H.264 CRF 17, maxrate 18M / bufsize 36M (the platform cap), veryfast
#   audio  AAC 256k
#   loudness integrated -14.7 LUFS (this lane's measured shipped-master target, judged inside
#          the article's ±1 LUFS gate around -14; the measured two-pass chain in
#          master_audio.sh enforces it — single-pass dynamic loudnorm is NOT the delivery path)
#          TP -2.0 dBTP
# Documented exceptions (not delivery): ship_examples.sh (repo-size example clips, CRF20/96k)
# and build_film.py's mono 24 kHz voice previews.
ENC_CRF=17
ENC_VMAXRATE=18M
ENC_VBUFSIZE=36M
ENC_AAC=256k
ENC_LUFS=-14.7
ENC_TP=-2.0
