/* wu_test_mask_41 — who owns a mask pixel when two bodies are in the frame.

   The defect this test exists for is measured on the two buffers it is given, not on a render: visibility calls a
   mask pixel SEEN unless the scene is nearer by more than 10 cm, and that band is exactly as wide as the distance
   between two people standing close together. At 6 cm of separation the body behind claims the body in front's pixels
   as its own and both read 1.00 visible while one is standing in front of the other. Nothing throws; the frame is
   measured wrongly.

   The cases below are synthetic depth buffers, so the arithmetic is checkable by hand:

     band   6 cm    the back body must lose exactly the pixels the front body covers, and count them as `over`
     touch  5 mm    closer than a depth buffer can separate: `touch`, not a made-up winner
     clear  0.55 m  a real occlusion -- present in BOTH arithmetic paths, so the attribution must not invent it
     twice  5 mm    one body drawn twice: the band's original job, which must not become occlusion
     phantom        a mask over empty scenery: `stray`, and seen == fit + stray (the veto's arithmetic)
     empty          a mask that covers nothing is not a measurement

   THE CONTROL IS IN THIS FILE. Every case also runs with flat = 1, the single-mask arithmetic the film used before
   the second mask existed, and the band case asserts that the flat path reproduces the defect (both ways read 1.00,
   over 0). A test that only asserted the fixed number would pass on a function that returned it by accident; this one
   fails if the attribution is removed, because flat is what removing it means. */
#include "wu_tests.h"

void wu_test_mask_41(void)
{
    enum { W = 32, H = 16, X0 = 8, XF = 16, XB = 24 };   /* front body x 8..15, back body x 8..23, rows 4..11 */
    static float mk[W * H], ot[W * H], sc[W * H];

    /* one silhouette: rows 4..11, columns x0..x1, at depth z; everything else is "nothing was drawn" */
#define FILL(buf, x0, x1, z) do {                                                    \
        for (int i = 0; i < W * H; ++i) (buf)[i] = WU_MASK_FAR;                      \
        for (int y = 4; y < 12; ++y)                                                 \
            for (int x = (x0); x < (x1); ++x) (buf)[y * W + x] = (z);                \
    } while (0)

    WuMask a, b, f;

    /* ---- band: 6 cm apart, inside the 10 cm tolerance ------------------------------------------------ */
    FILL(mk, X0, XF, 10.00f);            /* front body's own mask */
    FILL(ot, X0, XB, 10.06f);            /* back body's own mask: 6 cm further from the lens */
    FILL(sc, 0, 0, 50.0f);               /* the set, far behind everything */
    for (int y = 4; y < 12; ++y) {
        for (int x = X0; x < XF; ++x) sc[y * W + x] = 10.00f;      /* what the frame contains where the front body is */
        for (int x = XF; x < XB; ++x) sc[y * W + x] = 10.06f;      /* ... and where only the back body is */
    }

    int ok = wu_mask_attribute(ot, mk, sc, W, H, 0, &b);           /* the back body, told what the front body covers */
    CHECK(ok && b.over == 64 && b.hidden == 64 && b.seen == 64,
          "mask: 6 cm behind, the back body loses the 64 px the front body owns -> over %ld hidden %ld seen %ld",
          b.over, b.hidden, b.seen);
    CHECK(b.seen + b.hidden > 0 && (double)b.seen / (double)(b.seen + b.hidden) <= 0.51,
          "mask: 6 cm behind is not a clear view -> %.2f visible", (double)b.seen / (double)(b.seen + b.hidden));
    CHECK(b.fit == b.seen && b.stray == 0, "mask: the back body's mask still fits the drawn body -> fit %ld of seen %ld, stray %ld",
          b.fit, b.seen, b.stray);

    wu_mask_attribute(mk, ot, sc, W, H, 0, &a);                    /* the front body is not the one paying */
    CHECK(a.over == 0 && a.hidden == 0 && a.fit == 64,
          "mask: the body IN FRONT carries no occlusion -> over %ld hidden %ld fit %ld", a.over, a.hidden, a.fit);

    /* THE DEFECT, through the same function: without the other body's mask the 10 cm band swallows the 6 cm. */
    wu_mask_attribute(ot, mk, sc, W, H, 1, &f);
    CHECK(f.over == 0 && f.hidden == 0 && f.seen == 128,
          "mask: flat (single-mask) arithmetic reads the 6 cm overlap as nothing -> over %ld hidden %ld, %ld of 128 seen",
          f.over, f.hidden, f.seen);
    CHECK(b.over != f.over && b.hidden != f.hidden,
          "mask: the attribution changes the verdict at 6 cm (over %ld vs flat %ld) -- this is the check that fails "
          "when the second mask is not used", b.over, f.over);

    /* ---- touch: 5 mm, closer than a depth buffer can separate ---------------------------------------- */
    FILL(ot, X0, XB, 10.005f);
    for (int y = 4; y < 12; ++y)
        for (int x = XF; x < XB; ++x) sc[y * W + x] = 10.005f;
    wu_mask_attribute(ot, mk, sc, W, H, 0, &b);
    CHECK(b.touch == 64 && b.over == 0 && b.hidden == 0,
          "mask: 5 mm is reported as touching, not as an occlusion -> touch %ld over %ld hidden %ld",
          b.touch, b.over, b.hidden);
    wu_mask_attribute(ot, mk, sc, W, H, 1, &f);
    CHECK(f.touch == 0, "mask: flat arithmetic cannot see a 5 mm touch at all -> touch %ld", f.touch);

    /* ---- clear: 0.55 m, a real occlusion that both paths must report --------------------------------- */
    FILL(ot, X0, XB, 10.55f);
    for (int y = 4; y < 12; ++y)
        for (int x = XF; x < XB; ++x) sc[y * W + x] = 10.55f;
    wu_mask_attribute(ot, mk, sc, W, H, 0, &b);
    wu_mask_attribute(ot, mk, sc, W, H, 1, &f);
    CHECK(b.over == 64 && b.hidden == 64, "mask: 0.55 m behind is hidden by the body in front -> over %ld hidden %ld",
          b.over, b.hidden);
    CHECK(b.hidden == f.hidden && b.over == 64 && f.over == 0,
          "mask: at 0.55 m both paths see the occlusion (%ld px), and only the attribution names the body "
          "(over %ld vs flat %ld)", b.hidden, b.over, f.over);

    /* ---- twice: one body drawn twice, 5 mm of draw-path residue -------------------------------------- */
    FILL(mk, X0, XF, 10.000f);
    FILL(sc, X0, XF, 9.995f);            /* the scene's own copy of the same body, drawn 5 mm nearer */
    wu_mask_attribute(mk, NULL, sc, W, H, 0, &a);
    CHECK(a.hidden == 0 && a.seen == 64 && a.fit == 64,
          "mask: the same body drawn twice does not look occluded -> hidden %ld seen %ld fit %ld", a.hidden, a.seen, a.fit);

    /* ---- phantom: a mask over scenery two metres behind it ------------------------------------------- */
    FILL(sc, X0, XF, 12.0f);
    wu_mask_attribute(mk, NULL, sc, W, H, 0, &a);
    CHECK(a.stray == 64 && a.fit == 0 && a.seen == 64,
          "mask: a mask that agrees with no surface is stray, not seen-as-body -> stray %ld fit %ld seen %ld",
          a.stray, a.fit, a.seen);
    CHECK(a.seen == a.fit + a.stray, "mask: seen is exactly fit + stray -> %ld != %ld + %ld",
          a.seen, a.fit, a.stray);

    /* ---- midline: `below` is the part of the occlusion under the frame's centre ----------------------- */
    FILL(ot, X0, XB, 10.06f);
    FILL(mk, X0, XF, 10.00f);
    for (int y = 4; y < 8; ++y)           /* the front body covers only the LOWER half of the back body */
        for (int x = X0; x < XF; ++x) mk[y * W + x] = WU_MASK_FAR;
    FILL(sc, X0, XB, 10.06f);
    for (int y = 8; y < 12; ++y)
        for (int x = X0; x < XF; ++x) sc[y * W + x] = 10.00f;
    wu_mask_attribute(ot, mk, sc, W, H, 0, &b);
    CHECK(b.over == 32 && b.below == 32,
          "mask: an occlusion in the lower half is counted below the midline -> over %ld below %ld", b.over, b.below);

    /* ---- empty: a mask that covers nothing is not a measurement -------------------------------------- */
    FILL(mk, 0, 0, 0.0f);
    int got = wu_mask_attribute(mk, ot, sc, W, H, 0, &a);
    CHECK(got == 0 && a.seen + a.hidden == 0,
          "mask: an empty mask returns no measurement -> %ld seen, %ld hidden", a.seen, a.hidden);

#undef FILL
}
