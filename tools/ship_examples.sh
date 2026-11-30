#!/bin/sh
# Ship three examples end to end: render, encode, measure. Each is a different world from the same engine.
set -e
cd /opt/data/work/wubu3d
OUT=/opt/data/work/renders
mkdir -p "$OUT"

one() { # one <bin> <from> <to> <name>
    bin=$1; from=$2; to=$3; name=$4
    echo "--- $name ($bin $from..$to)"
    ./$bin /tmp/ex_$name.y4m /tmp/ex_$name.wav --from=$from --to=$to 2>&1 | tail -1
    ffmpeg -v error -y -i /tmp/ex_$name.y4m -i /tmp/ex_$name.wav \
        -c:v libx264 -crf 20 -pix_fmt yuv420p -c:a aac -b:a 96k -shortest "$OUT/ex_$name.mp4"
    PYTHONPATH=/opt/data/shitpost-box/pylibs python3 /opt/data/cache/scratch/msat.py "$OUT/ex_$name.mp4"
}

# 1: the street dialogue, cut sequence
one film10 908 990 A_street
# 2: the city with the car
one film2 240 330 B_city
# 3: the rail incident
one why 1280 1350 C_rail

ls -l "$OUT"/ex_*.mp4
