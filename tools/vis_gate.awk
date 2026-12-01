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
        printf("  FAIL %s shot %d: median %.3f visible over %d frames (worst %.3f) -- the shot hides its subject\n",
               bin, cur, m, nv, wmin); bad++
    }
    printf("  %s shot %d: median %.3f, worst %.3f over %d frames\n", bin, cur, m, wmin, nv)
    if (shots == 1 || m < wm) wm = m
    if (shots == 1 || wmin < wf) wf = wmin
}
BEGIN { bad = 0; cur = -1; nv = 0; shots = 0; lines = 0; wm = 1.0; wf = 1.0 }
/^vis frame/ {
    if (index($0, "MASK IS NOT THE DRAWN BODY")) {
        printf("  FAIL %s frame %s (shot %s): the silhouette measured is not the body drawn\n", bin, $3, $5); bad++; next
    }
    if (index($0, "SUBJECT NOT IN FRAME")) {
        printf("  FAIL %s frame %s (shot %s): the shot stages cast and shows none\n", bin, $3, $5); bad++; next
    }
    if ($6 != "actor") { printf("  FAIL %s: unparsed visibility line: %s\n", bin, $0); bad++; next }
    f = $3 + 0; s = $5 + 0; vis = $8 + 0
    cov = $9; gsub(/[()]/, "", cov); split(cov, ab, "/")
    if (area > 0 && ab[1] * 100 >= area * cover) {
        printf("  FAIL %s frame %d (shot %d): cast covers %d/%d px -- the camera is inside the body\n", bin, f, s, ab[1], area); bad++
    }
    if (vis < hid) {
        printf("  FAIL %s frame %d (shot %d): reads %.2f visible -- below %.2f is a disappearance, not an occlusion\n",
               bin, f, s, vis, hid); bad++
    }
    if (s != cur) { flush(); cur = s; nv = 0; wmin = 1.0 }
    v[++nv] = vis
    if (vis < wmin) wmin = vis
    lines++
}
END {
    flush()
    if (shots != want) { printf("  FAIL %s: %d shot(s) measured of %d named\n", bin, shots, want); bad++ }
    if (lines == 0) { printf("  FAIL %s: no reading for any planned frame\n", bin); bad++ }
    printf("  %s: %d frames measured, %d shots of %d, %d per shot (%s)\n", bin, lines, shots, want, per, planner)
    printf("VG %d %d %.3f %.3f\n", bad, shots, wm, wf)
}
