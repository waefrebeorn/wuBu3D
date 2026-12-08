#!/bin/sh
# vis_gate: every shot must show its subject -- and every shot must be looked at.
#
# THE DEFECT (item 30). This gate chose six frames per film by index, i/6 + 1/12 of the length. On the four reels
# those six indices landed in 24 of the fleet's 67 shots, never once in shot 0, so 43 shots -- 64% -- were never
# measured while the gate printed PASS on the strength of the six it happened to hit. A gate that samples a film
# cannot answer for the film.
#
# WHAT IT DOES NOW. It asks the binary for its PLAN (WU_SHOT_PLAN=<n>), which cut_plan() derives from the film's own
# cut: n frames inside every shot, the first being the shot's first frame and the last its last, so a camera that only
# comes right at the end of a dolly is still seen. It renders exactly those frames in ONE process (--frames=...) and
# requires:
#
#   * the plan names every shot the header counts -- measured coverage, not the hope of landing in one;
#   * every planned frame produced a reading (a plan of 45 that yields 40 lines is a run that stopped without saying);
#   * THE SHOT, NOT THE FRAME, is what can be hidden: a shot fails when the MEDIAN of its samples is below 0.75. A
#     bench crossing one frame at 0.73 is an occlusion; a character behind a building for the whole shot is a shot
#     nobody can read. Measuring a median needs more than one frame per shot, which is the other half of the fix;
#   * THE NUMBER IS VISIBILITY ABOVE THE FRAME'S MIDLINE. The whole-body figure counts the legs behind a pavement, a kerb
#     or the ground at his feet as occlusion, and this gate's own calibration already called a head-over-a-wall frame
#     (0.25) legible. why shot 2 measures 0.41 whole and 1.00 above: every one of its 23823 hidden pixels is below the
#     midline -- the character's own legs behind the kerb. A wall in front of a standing figure hides the head too, so
#     it still fails. The whole-body number keeps its own floor (below);
#   * no single reading may fall below 0.25 -- the band the confirmed failures occupy (0.01-0.28): a disappearance,
#     not an occlusion;
#   * a cast covering >= 95% of the frame fails: that is the camera inside the body;
#   * a reading whose mask does not fit the drawn body (item 29) fails rather than being believed;
#   * SUBJECT NOT IN FRAME fails: the renderer prints it when a shot stages cast and measures nothing.
#
# THE ORDER CHECK. The reframe angle used to be chosen on whatever frame of the shot this process rendered FIRST, so
# `./film10 --from=110 --to=110` and frame 110 of a full render were two different pictures. The gate re-renders one
# planned frame of every film by itself and requires the same angle the batch chose. That is the rule that makes a
# sampled reading mean anything: the frame a gate measures must be the frame the film renders.
#
# WU_NO_AUTOFIX=1 shows what a film scores without the reframe. WU_VIS_GRID=1 is the CONTROL: it restores the six-index
# sampler this gate used to be, and the coverage rule fails it -- "the plan names 6 of 12 shots".
#
# usage: sh tools/vis_gate.sh [samples-per-shot]        (default 3: first, middle and last frame of every shot)
set -u
PER=${1:-3}
FLOOR=0.75
HIDDEN=0.25
COVER=95
FIT=0.90
FILMS=${WU_VIS_FILMS:-"film2 why toon film10"}
fail=0
tot_films=0
tot_shots=0
worst_med=1.0
worst_frame=1.0
# PER-RUN SCRATCH, in a directory of its own. These paths used to be fixed ($VG/vis.txt and friends), and the box
# routinely has two sessions in it: two gates running at once wrote each other's file, and the second printed
# "film10: 33 frames measured, 11 shots of 12" plus "no reframe decision to compare (batch '')" on a film that measures
# 36/12 and 12/12 when it runs alone. A gate that cannot run beside itself reports the other run, not the film.
VG=${TMPDIR:-/tmp}/vg.$$
mkdir -p "$VG"
trap 'rm -rf "$VG"' EXIT
: > "$VG/summary.txt"

for bin in $FILMS; do
    [ -x "./$bin" ] || continue
    hdr=$(./$bin $VG/v.y4m $VG/v.wav --from=0 --to=0 2>&1)
    total=$(printf '%s' "$hdr" | sed -n 's/.*, \([0-9]\{1,\}\) frames at.*/\1/p' | head -1)
    dim=$(printf '%s' "$hdr" | sed -n 's/.*frames at \([0-9]\{1,\}\)x\([0-9]\{1,\}\).*/\1 \2/p' | head -1)
    nshots=$(printf '%s' "$hdr" | sed -n 's/^toon: \([0-9]\{1,\}\) shots.*/\1/p' | head -1)
    if [ -z "${total:-}" ] || [ -z "${dim:-}" ] || [ -z "${nshots:-}" ]; then
        echo "  FAIL $bin: no frame count, frame size or shot count in its header"
        fail=1; continue
    fi
    area=$(( ${dim%% *} * ${dim##* } ))

    if [ "${WU_VIS_GRID:-0}" = 1 ]; then
        # THE CONTROL: the pre-item-30 sampler, six uniform indices, one process per frame exactly as it was.
        frames=""
        i=0
        while [ "$i" -lt 6 ]; do
            f=$(( i * total / 6 + total / 12 ))
            frames="${frames:+$frames,}$f"
            i=$(( i + 1 ))
        done
        pshots=0
        plannote="uniform grid (control)"
    else
        # --from=0 --to=0 so a binary that does not know WU_SHOT_PLAN renders ONE frame and answers nothing, instead of
        # quietly rendering the whole film.
        plan=$(WU_SHOT_PLAN=$PER ./$bin $VG/v.y4m $VG/v.wav --from=0 --to=0 2>/dev/null)
        frames=$(printf '%s\n' "$plan" | sed -n 's/^plan frame \([0-9]\{1,\}\) shot [0-9]\{1,\}$/\1/p' | paste -sd, -)
        pshots=$(printf '%s\n' "$plan" | sed -n 's/^plan frame [0-9]\{1,\} shot \([0-9]\{1,\}\)$/\1/p' | sort -n -u | wc -l)
        plannote="cut plan"
    fi
    if [ -z "${frames:-}" ]; then
        echo "  FAIL $bin: the binary printed no sampling plan (WU_SHOT_PLAN=$PER) -- this gate cannot name a frame"
        fail=1; continue
    fi
    if [ "${WU_VIS_GRID:-0}" != 1 ] && [ "$pshots" -ne "$nshots" ]; then
        echo "  FAIL $bin: the plan names $pshots of $nshots shots -- a shot nobody sampled is a shot nobody checked"
        fail=1
    fi

    # ONE PROCESS renders the whole plan. WU_VIS=1 puts one line per frame on stderr. It is the same pass subject_gate
    # asks for -- same binary, same frames, same command -- so it is rendered once and shared (tools/vis_pass.sh): a
    # second render of a deterministic film cannot say anything the first did not. The note says whether the lines came
    # from this run or from a cached render of this exact binary, because a number has to know where it came from.
    note=$(sh tools/vis_pass.sh "$bin" "$frames" "$VG/vis.txt") || {
        echo "  FAIL $bin: the measurement pass did not render every planned frame"; fail=1; continue; }
    echo "  $note"

    # AN INSERT HAS NO ACTOR TO SEE, ON PURPOSE. A negative ask in the shot table (want = -1) is a shot the writer placed
    # with nobody in it; the film stages the cast off-axis and the visibility pass reads 0. Measured: "FAIL film2 frame
    # 1571 (shot 26:): the shot stages cast and shows none" x3, "28 shot(s) measured of 29 named". Those frames are
    # counted and reported, not judged against a floor that measures the wrong thing -- but the shot must still be
    # DECLARED as an insert, so a shot that loses its actor by accident still fails.
    ins=$(awk '/TOON_SHOT[[]/{f=1;n=0;next} f&&/^};/{f=0} f&&/^    [{]/{ n++; if ($0 ~ /-1[.]000f/) printf "%d ", n - 1 }' \
          ${SCRIPT:-tools/${bin}_script.h} 2>/dev/null)
    # HEAD_B (subject key): a head close-up on actor B (head_b=1, the row's last field) -- judged on B's
    # readings; A's are ignored (he is legitimately out of frame). Positional rows only; filmc rows end in a
    # float and builder rows in sit_on 0.0f, so a last field of exactly "1" is unambiguous.
    headb=$(awk '/TOON_SHOT[[]/{f=1;n=0;next} f&&/^};/{f=0} f&&/^    [{]/{ n++; line=$0; sub(/.*,[ ]*/, "", line); sub(/[ }].*/, "", line); if (line == "1") printf "%d ", n - 1 }' \
          ${SCRIPT:-tools/${bin}_script.h} 2>/dev/null)
    report=$(awk -v bin="$bin" -v ins="$ins" -v headb="$headb" -v floor="$FLOOR" -v hid="$HIDDEN" -v cover="$COVER" -v fitf="$FIT" \
                 -v area="$area" -v want="$nshots" -v per="$PER" -v planner="$plannote" \
                 -f tools/vis_gate.awk $VG/vis.txt)
    printf '%s\n' "$report" | grep -v '^VG '
    vg=$(printf '%s\n' "$report" | grep '^VG ')
    set -- $vg
    [ "${1:-x}" = VG ] || { echo "  FAIL $bin: the measurement pass produced no verdict"; fail=1; continue; }
    [ "$2" -eq 0 ] || fail=1
    printf '%s %s %s %s\n' "$bin" "$2" "$3" "$4" >> $VG/summary.txt
    tot_films=$(( tot_films + 1 ))
    tot_shots=$(( tot_shots + $3 ))
    worst_med=$(awk -v a="$worst_med" -v b="$4" 'BEGIN{print (b<a)?b:a}')
    worst_frame=$(awk -v a="$worst_frame" -v b="$5" 'BEGIN{print (b<a)?b:a}')

    # THE ORDER CHECK: one planned frame of this shot rendered BY ITSELF must choose the same angle as the batch.
    last=$(printf '%s' "$frames" | awk -F, '{print $NF}')
    batch=$(grep '^autofix' $VG/vis.txt | tail -1 | sed -n 's/.*chose \([-0-9]*\) deg.*/\1/p')
    bshot=$(grep '^autofix' $VG/vis.txt | tail -1 | sed -n 's/^autofix shot \([0-9]*\):.*/\1/p')
    solo=$(WU_VIS=1 ./$bin $VG/v.y4m $VG/v.wav --from=$last --to=$last 2>&1 |
           grep -m1 "^autofix" | sed -n 's/.*chose \([-0-9]*\) deg.*/\1/p')
    if [ -z "${batch:-}" ] || [ -z "${solo:-}" ]; then
        echo "  FAIL $bin: no reframe decision to compare (batch '${batch:-}', single '${solo:-}')"
        fail=1
    elif [ "$batch" != "$solo" ]; then
        echo "  FAIL $bin: shot ${bshot:-?} chose ${batch} deg in the batch and ${solo} deg alone at frame $last"
        echo "        -- the shot's camera depends on which frame was rendered first"
        fail=1
    fi
done

if [ "$fail" = 0 ]; then
    echo "vis_gate: PASS ($tot_shots shots in $tot_films films, worst shot median $worst_med, worst frame $worst_frame, floor $FLOOR)"
else
    echo "vis_gate: FAIL (worst shot median $worst_med, worst frame $worst_frame)"
fi
exit $fail
