# vis_gate.awk -- the verdict pass of tools/vis_gate.sh: per-frame rules, then the shot.
#
# The unit of the question is the SHOT, not the frame: one frame of a shot at 0.73 is a bench crossing the lens for a
# moment, while a shot whose median is 0.62 is a shot nobody can read. Measuring a median is only possible because the
# plan gives more than one frame per shot (cut_plan, src/wu_cut.c). The rules themselves are documented in vis_gate.sh.
function flush(   i, j, t, m) {
    if (nv == 0) return
    for (i = 1; i <= nv; ++i) w[i] = v[i]
    for (i = 1; i <= nv; ++i) for (j = i + 1; j <= nv; ++j) if (w[j] < w[i]) { t = w[i]; w[i] = w[j]; w[j] = t }
    m = (nv % 2) ? w[(nv + 1) / 2] : 0.5 * (w[nv / 2] + w[nv / 2 + 1])
    shots++
    if (m < floor) {
        printf("  FAIL %s shot %d: median %.3f visible above the midline over %d frames (worst %.3f) -- the shot hides its subject\n",
               bin, cur, m, nv, wmin); bad++
    }
    printf("  %s shot %d: median %.3f above the midline, worst %.3f, over %d frames\n", bin, cur, m, wmin, nv)
    if (shots == 1 || m < wm) wm = m
    if (shots == 1 || wmin < wf) wf = wmin
}
BEGIN {
    bad = 0; cur = -1; nv = 0; shots = 0; lines = 0; wm = 1.0; wf = 1.0
    nins = 0; insl = 0
    n = split(ins, a, " ")
    for (i = 1; i <= n; ++i) if (a[i] != "") { IS[a[i] + 0] = 1; nins++ }
    n = split(headb, a, " ")
    for (i = 1; i <= n; ++i) if (a[i] != "") HB[a[i] + 0] = 1
}
/^vis frame/ {
    # THE INSERT TEST COMES FIRST. Its frames print "SUBJECT NOT IN FRAME", which is right about the picture and wrong
    # about the film (the cast is off-axis on purpose), and the first version of this block tested it AFTER those two
    # checks -- the insert lines had already been consumed and the count read 0 frames. Parse the shot, then decide.
    split($0, vv, " ")
    if ((vv[5] + 0) in IS) { insl++; lines++; sn = vv[5] + 0; if (cur != sn) { flush(); cur = sn }; nv = 0; next }
    # HEAD_B: B is the subject -- skip A's readings (he is out of frame on purpose). The no-actor line has no
    # "actor A" in it and still fails below, as it should.
    if ((vv[5] + 0) in HB && index($0, "actor A")) { lines++; next }
    if (index($0, "MASK IS NOT THE DRAWN BODY")) {
        printf("  FAIL %s frame %s (shot %s): the silhouette measured is not the body drawn\n", bin, $3, $5); bad++; next
    }
    if (index($0, "SUBJECT NOT IN FRAME")) {
        printf("  FAIL %s frame %s (shot %s): the shot stages cast and shows none\n", bin, $3, $5); bad++; next
    }
    if ($6 != "actor") { printf("  FAIL %s: unparsed visibility line: %s\n", bin, $0); bad++; next }
    f = $3 + 0; s = $5 + 0; vis = $8 + 0
    # FIELD 10, NOT 9: the line reads "0.33 visible (11769/35592)", so $9 is the word and $10 the counts. The first
    # version of this pass read $9, split the word "visible" into nothing, and left the cast-covers-the-frame rule
    # comparing 0 against the frame -- a rule that could never fire.
    cov = $10; gsub(/[()]/, "", cov); split(cov, ab, "/")
    # ABOVE THE MIDLINE IS THE NUMBER THAT ANSWERS "can you see the character". The whole-body figure counts the legs
    # behind a pavement, a kerb or the ground at his feet as occlusion -- and the gate's own calibration says a
    # head-over-a-wall frame (0.25) is legible. why shot 2 measures 0.41 whole and 1.00 above: every hidden pixel of
    # it is below the midline, which is the character's own legs behind the kerb. A wall in front of a standing figure
    # hides the head too, so it still fails. The whole-body number is still printed and still has its floor.
    up = vis
    if (match($0, /hidden [0-9]+, [0-9]+ of it below midline/)) {
        n = split(substr($0, RSTART, RLENGTH), hw, /[ ,]+/)
        if (n >= 4) {
            hid_px = hw[2] + 0; below_px = hw[3] + 0
            # (seen + hidden-below-the-midline) / TOTAL: the pixels behind the subject above the midline are the ones
            # that hide him. ab[2] is the total, ab[1] the seen -- dividing by (seen+total) was the first version of this line.
            if (ab[2] > 0) up = (ab[1] + below_px) / ab[2]
        }
    }
    if (area > 0 && ab[1] * 100 >= area * cover) {
        printf("  FAIL %s frame %d (shot %d): cast covers %d/%d px -- the camera is inside the body\n", bin, f, s, ab[1], area); bad++
    }
    if (vis < hid) {
        printf("  FAIL %s frame %d (shot %d): reads %.2f visible -- below %.2f is a disappearance, not an occlusion\n",
               bin, f, s, vis, hid); bad++
    }
    if (s != cur) { flush(); cur = s; nv = 0; wmin = 1.0 }
    v[++nv] = up
    if (up < wmin) wmin = up
    lines++
}
END {
    flush()
    if (nins > 0) printf("  %s: %d insert(s) declared (no actor by design), %d frame(s) counted and not measured\n", bin, nins, insl)
    if (shots != want - nins) { printf("  FAIL %s: %d shot(s) measured of %d named, %d insert(s)\n", bin, shots, want, nins); bad++ }
    if (lines == 0) { printf("  FAIL %s: no reading for any planned frame\n", bin); bad++ }
    printf("  %s: %d frames measured, %d shots of %d, %d per shot (%s)\n", bin, lines, shots, want, per, planner)
    printf("VG %d %d %.3f %.3f\n", bad, shots, wm, wf)
}
